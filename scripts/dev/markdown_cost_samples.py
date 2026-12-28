"""Strict workload and nearest-rank checks for Markdown model probes."""
import re

if __package__:
    from .chart_pairs import metric
else:
    from chart_pairs import metric

PHASES = {"table": ("replace", "undo"), "rows": ("replace", "undo"),
          "columns": ("replace", "undo", "redo"),
          "cursor": ("cold", "revisit"), "edits": ("after_insert", "after_undo"),
          "transactions": ("insert", "insert_jump", "undo", "undo_jump"),
          "actions": ("select_left", "select_roundtrip", "select_backspace")}
NESTED = {"transactions": (("insert", "insert_jump"), ("undo", "undo_jump")),
          "actions": (("select_left", "select_roundtrip"),)}
TABLE_MODES = ("table", "rows", "columns")
ROUNDS = 30


def _workloads(mode):
    if mode in ("rows", "table"):
        operations = ("remove", "insert") if mode == "rows" else ("same", "grow")
        for rows in (10000, 100000):
            for location, row in (("middle", rows // 2), ("last", rows - 1)):
                for grow, operation in enumerate(operations):
                    fields = dict(scope="editor", rows=rows, row=row, grow=grow)
                    if mode == "rows":
                        fields.update(op=operation)
                    yield f"{rows}-{location}-{operation}", fields
    elif mode == "columns":
        for rows in (10000, 100000):
            for operation in ("remove", "insert"):
                yield f"{rows}-column-{operation}", dict(scope="editor", rows=rows, row=rows // 2,
                                                        column=1, op=operation)
    elif mode in ("cursor", "edits", "transactions", "actions"):
        # Exact UTF-8 sizes and stops emitted by tests/markdown/cursor_cost.cpp.
        for label, size, far, near in (("cjk", 1048575, 917490, 131070),
                                       ("indicators", 1048576, 917504, 131072),
                                       # Jump past the second cluster, immediately before 'z'.
                                       ("marks", 1056771, 1056770, 524289),
                                       ("joiners", 1056767, 1056766, 524287),
                                       ("sparse", 573442, 49152, 12288)):
            yield label, dict(scope="editor", fixture=label, bytes=size, far=far,
                              near=near if mode == "cursor" else 0)
    else:
        raise ValueError("unknown Markdown workload")


def _validate(run, mode):
    workloads = dict(_workloads(mode))
    if list(run) != list(workloads):
        raise ValueError("incomplete or reordered Markdown run")
    for group, fields in workloads.items():
        row = run[group]
        fields.update(warmup=5, rounds=ROUNDS)
        table = mode in TABLE_MODES
        if table:
            # A work counter, not an input: optimizations can change it.
            if row.get("max_parsed") not in (1, 2, 3):
                raise ValueError(f"{group}: invalid block count")
            fields.update(max_parsed=row["max_parsed"])
        for phase in PHASES[mode]:
            samples = row.get(phase + "_ns")
            if (not isinstance(samples, list) or len(samples) != ROUNDS or
                    any(type(n) is not int or not 0 <= n < 2**63 for n in samples)):
                raise ValueError(f"{group}: invalid {phase} samples")
            fields[phase + "_ns"] = samples
            ordered = sorted(samples)
            for rank in (50, 95):
                fields[f"{phase}_p{rank}_ns"] = ordered[(rank * ROUNDS - 1) // 100]
        for action, transaction in NESTED.get(mode, ()):
            samples = zip(row[action + "_ns"], row[transaction + "_ns"], strict=True)
            if any(part > total for part, total in samples):
                raise ValueError(f"{group}: {action} exceeds its transaction duration")
        fields.update(source="restored" if table else "verified")
        if list(row.items()) != list(fields.items()):
            raise ValueError(f"{group}: unexpected workload, field order or percentiles")


def _number(text):
    if not re.fullmatch(r"0|[1-9][0-9]{0,18}", text):
        raise ValueError("invalid numeric field")
    return int(text)


def parse(stdout, mode):
    tag = "table.cost" if mode in TABLE_MODES else "cursor.cost"
    run = {}
    for (group, _), line in zip(_workloads(mode), stdout.splitlines(), strict=True):
        words = line.split(" ")
        if words[0] != tag:
            raise ValueError(f"{group}: expected {tag}")
        row = {}
        for word in words[1:]:
            key, sep, value = word.partition("=")
            if not sep or key in row:
                raise ValueError(f"{group}: invalid or duplicate field {key}")
            if key in ("scope", "fixture", "op", "source"):
                row[key] = value
            elif key in (phase + "_ns" for phase in PHASES[mode]):
                row[key] = [_number(n) for n in value.split(",")]
            else:
                row[key] = _number(value)
        run[group] = row
    _validate(run, mode)
    return run


def compare(pairs, mode):
    """Compare per-process percentiles. Never pool raw rounds across pairs."""
    if not pairs or len(pairs) % 2 or any(len(pair) != 2 for pair in pairs):
        raise ValueError("need a positive even number of complete pairs")
    for pair in pairs:
        for run in pair:
            _validate(run, mode)
    names = [f"{phase}_p{rank}_ns" for phase in PHASES[mode] for rank in (50, 95)]
    return {group: {name: metric([(a[group][name], b[group][name]) for a, b in pairs])
                    for name in names} for group in pairs[0][0]}
