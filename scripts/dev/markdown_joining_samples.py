"""Validate native rich_joining_cost_test samples without running executables."""
import re

if __package__:
    from .chart_pairs import metric
else:
    from chart_pairs import metric

GROUPS = {"arabic-first": [], "latin-first": ["--latin-first"]}
PHASES = ("cold", "idle", "edit", "undo")
COUNTERS = ("glyphs", "lookups", "misses", "evictions", "us")
FIELDS = re.compile(r"backend=(directwrite|harfbuzz|core_text)" + "".join(
    rf" {key}=(0|[1-9][0-9]{{0,18}})" for key in COUNTERS))


def parse(stdout, flags):
    if not isinstance(stdout, str) or flags not in GROUPS.values():
        raise ValueError("expected joining probe text and a known script order")
    lines = stdout.replace("\r\n", "\n").split("\n")
    if len(lines) != 9 or lines.pop() != "":
        raise ValueError("expected eight complete joining samples")
    rows = {}
    scripts = [("arabic", 3840), ("latin", 2880)]
    for script, size in reversed(scripts) if flags else scripts:
        for phase in PHASES:
            prefix = f"joining.cost script={script} phase={phase} letters=960 bytes={size} runs=960 "
            line = lines.pop(0)
            match = FIELDS.fullmatch(line, len(prefix)) if line.startswith(prefix) else None
            if not match:
                raise ValueError(f"unexpected joining sample: {line!r}")
            backend, *values = match.groups()
            row = dict(zip(COUNTERS, map(int, values), strict=True))
            if (max(row.values()) >= 2**63 or not row["glyphs"] or not row["lookups"] or
                    not row["evictions"] <= row["misses"] <= row["lookups"] or
                    (phase == "idle" and row["misses"])):
                raise ValueError(f"invalid joining counters: {line!r}")
            rows[f"{script}_{phase}"] = dict(row, backend=backend)
    if len({row["backend"] for row in rows.values()}) != 1:
        raise ValueError("native backend changed during run")
    return rows


def compare(pairs, count):
    if type(count) is not int or count <= 0 or count % 2:
        raise ValueError("--pairs must be positive and even")
    if not isinstance(pairs, dict) or pairs.keys() != GROUPS.keys():
        raise ValueError("expected both joining groups")
    workloads = {}

    def verify(record, flags):
        if (not isinstance(record, dict) or type(record.get("exit_code")) is not int or
                record["exit_code"] != 0 or not isinstance(record.get("stderr"), str)):
            raise ValueError("expected a successful process record")
        rows = parse(record.get("stdout"), flags)
        for name, row in rows.items():
            # A faster result from different glyphs, cache traffic or a
            # different shaping backend is not a copy-cost comparison.
            work = {k: v for k, v in row.items() if k != "us"}
            if workloads.setdefault(name, work) != work:
                raise ValueError(f"joining workload changed: {name}")
        return rows

    summary = {}
    rank = (95 * count - 1) // 100
    for group, flags in GROUPS.items():
        runs = pairs[group]
        if (not isinstance(runs, list) or len(runs) != count or
                any(not isinstance(pair, list) or len(pair) != 2 for pair in runs)):
            raise ValueError(f"incomplete joining group: {group}")
        verified = [(verify(a, flags), verify(b, flags)) for a, b in runs]
        summary[group] = {}
        for name, work in workloads.items():
            points = [(a[name]["us"], b[name]["us"]) for a, b in verified]
            summary[group][name] = dict(metric(points), workload=work,
                p95=[sorted(side)[rank] for side in zip(*points)], ties=sum(a == b for a, b in points))
    return summary
