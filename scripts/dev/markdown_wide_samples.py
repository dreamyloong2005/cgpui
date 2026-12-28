"""Validate wide_line_test output and compare per-process timings in microseconds."""
import re

if __package__:
    from .chart_pairs import metric
else:
    from chart_pairs import metric

GROUPS = {"list-first": [], "table-first": ["--table-first"],
          "list-first-prime": ["--prime-cjk"], "table-first-prime": ["--table-first", "--prime-cjk"]}
TIMES = ("cold_us", "idle_us", "splice_us", "edit_draw_us")
LENGTHS = (32781, 32798)
SCHEMA = "cgpui.wide-line.v2"


def _fields(line, tag, keys):
    pattern = re.escape(tag) + "".join(f" {key}=(0|[1-9][0-9]{{0,18}})" for key in keys)
    match = re.fullmatch(pattern, line)
    if not match or any(int(n) >= 2**63 for n in match.groups()):
        raise ValueError(f"unexpected wide fields: {line!r}")
    return dict(zip(keys, map(int, match.groups()), strict=True))


def parse(stdout, flags):
    if not isinstance(stdout, str) or flags not in GROUPS.values():
        raise ValueError("expected wide_line_test text and a known flag sequence")
    lines = stdout.replace("\r\n", "\n").split("\n")
    prime = "--prime-cjk" in flags
    if len(lines) != 3 + prime or lines.pop() != "":
        raise ValueError("unexpected wide output length")
    result = {"prime_us": _fields(lines.pop(0), "wide.prime", ("us",))["us"] if prime else None}
    first = int("--table-first" in flags)
    for key, table in (("first", first), ("second", 1 - first)):
        row = _fields(lines.pop(0), "wide.line", ("table", "input", "longest", *TIMES))
        if (row["table"], row["input"], row["longest"]) != (table, LENGTHS[table], 3840):
            raise ValueError(f"unexpected wide fixture {key}: {row}")
        result[key] = row
    return result


def _verified(run, flags):
    if (not isinstance(run, dict) or type(run.get("exit_code")) is not int or run["exit_code"] != 0
            or not isinstance(run.get("stderr"), str)):
        raise ValueError("expected a successful process record")
    parsed = parse(run.get("stdout"), flags)
    if (any(key not in run or run[key] != value for key, value in parsed.items())
            or type(run["prime_us"]) is not type(parsed["prime_us"])
            or any(type(n) is not int for side in ("first", "second") for n in run[side].values())):
        raise ValueError("wide fields do not match raw stdout")
    return parsed


def _metric(points):
    # Compute P95 across independent processes, not across both rows in a process.
    rank = (95 * len(points) - 1) // 100
    return dict(metric(points), p95=[sorted(side)[rank] for side in zip(*points)],
                ties=sum(a == b for a, b in points))


def compare(pairs, count=None, *, schema="cgpui.wide-line.v1"):
    """Replay v1 by default. Pass the report schema (or SCHEMA to upgrade older raw pairs)."""
    if schema not in ("cgpui.wide-line.v1", SCHEMA):
        raise ValueError("unknown wide-line schema")
    if not isinstance(pairs, dict) or pairs.keys() != GROUPS.keys():
        raise ValueError("expected exactly four wide groups")
    if count is None and isinstance(pairs["list-first"], list):
        count = len(pairs["list-first"])
    if type(count) is not int or count <= 0 or count % 2:
        raise ValueError("--pairs must be positive and even")
    summary = {}
    for group, flags in GROUPS.items():
        runs = pairs[group]
        if (not isinstance(runs, list) or len(runs) != count or
                any(not isinstance(pair, list) or len(pair) != 2 for pair in runs)):
            raise ValueError(f"incomplete group: {group}")
        verified = [(_verified(a, flags), _verified(b, flags)) for a, b in runs]
        times = TIMES
        if schema == SCHEMA:
            # Adjacent phases can peak in different runs. Sum only within the
            # same process and fixture, before taking percentiles or pairing.
            times += ("edit_total_us",)
            for pair in verified:
                for run in pair:
                    for row in (run["first"], run["second"]):
                        row["edit_total_us"] = row["splice_us"] + row["edit_draw_us"]
        rows = {f"{side}_{key}": _metric([(a[side][key], b[side][key]) for a, b in verified])
                for side in ("first", "second") for key in times}
        if "--prime-cjk" in flags:
            rows["prime_us"] = _metric([(a["prime_us"], b["prime_us"]) for a, b in verified])
        summary[group] = rows
    return summary
