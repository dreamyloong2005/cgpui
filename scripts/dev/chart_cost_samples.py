"""Validation and paired statistics for the six lab_charts_cost workloads."""
from math import isfinite
import re

if __package__:
    from .chart_pairs import metric as paired_metric
else:
    from chart_pairs import metric as paired_metric

HEADER = ("charts.cost initial=1000000 dpi=1 sampling=extrema input=injected"
          " update=handler_or_show_or_append redraw=layout_plus_paint_list"
          " upload=request_only gpu=0 physical_input=0")
GROUPS = ("idle", "hover", "pan", "append_history", "append_follow", "append_full")
PHASES = ("update", "layout", "paint", "redraw")
TIMES = {f"{phase}_p{rank}_us" for phase in PHASES for rank in (50, 95)}


def _workload(group):
    append = group.startswith("append_")
    before, after = (1020480, 1143360) if append else (1000000, 1000000)
    full = group in ("idle", "hover", "append_full")
    renders = 30 if group in ("pan", "append_follow", "append_full") else 0
    return dict(group=group, clock="cpu_wall", renderer="none", present="0", plot="1024x422",
                warmup="5", rounds="30", append_per_step="4096" if append else "0",
                source_before=str(before), source_after=str(after),
                visible_before=str(before if full else 250000),
                visible_after=str(after if full else 250000),
                queries_delta=str(renders), builds_delta=str(renders),
                upload_requests_delta=str(renders), requested_bytes_delta=str(renders * 1024 * 422 * 4),
                checks="ok")


def _validate(group, row):
    expected = _workload(group)
    counters = {"vertices_after", "inspected_cached"}
    if set(row) != expected.keys() | counters | TIMES or any(row[k] != v for k, v in expected.items()):
        raise ValueError(f"{group}: unexpected workload or incomplete sample")
    for name in counters:
        if not re.fullmatch(r"[1-9][0-9]*", row[name]):
            raise ValueError(f"{group}: invalid {name}")
    if int(row["vertices_after"]) > 4 * (1024 + 2):
        raise ValueError(f"{group}: more vertices than the bucket budget")
    for name in TIMES:
        value = row[name]
        if not re.fullmatch(r"[0-9]+(?:\.[0-9]+)?", value) or not isfinite(float(value)):
            raise ValueError(f"{group}: invalid {name}")
    for phase in PHASES:
        if float(row[phase + "_p50_us"]) > float(row[phase + "_p95_us"]):
            raise ValueError(f"{group}: inverted {phase} percentiles")


def parse(stdout):
    lines = stdout.splitlines()
    if len(lines) != 1 + len(GROUPS) or lines[0] != HEADER:
        raise ValueError("not a complete lab_charts_cost run")
    groups = {}
    for group, line in zip(GROUPS, lines[1:]):
        words = line.split()
        if not words or words[0] != "charts.cost":
            raise ValueError(f"{group}: missing results")
        row = {}
        for word in words[1:]:
            key, sep, value = word.partition("=")
            if not sep or key in row:
                raise ValueError(f"{group}: invalid or duplicate field {key}")
            row[key] = value
        _validate(group, row)
        groups[group] = row
    return groups


def compare(pairs):
    """Each pair is ordered by variant, not by launch order. Never pool rounds."""
    if not pairs or len(pairs) % 2:
        raise ValueError("need a positive even number of pairs")
    workload = {}
    for pair in pairs:
        if len(pair) != 2:
            raise ValueError("incomplete pair")
        for run in pair:
            if set(run) != set(GROUPS):
                raise ValueError("incomplete run")
            for group, row in run.items():
                _validate(group, row)
                fixed = {k: v for k, v in row.items() if k not in TIMES}
                if workload.setdefault(group, fixed) != fixed:
                    raise ValueError(f"{group}: workload changed between processes")
    summary = {}
    for group in GROUPS:
        summary[group] = {}
        for metric in sorted(TIMES):
            points = [(float(a[group][metric]), float(b[group][metric])) for a, b in pairs]
            summary[group][metric] = paired_metric(points)
    return summary
