"""Independent Grid Lanes baseline probes: compare advances and all native ink."""
import math

from . import boxes, lanes_baseline_ink, lanes_baseline_flex, lanes_baseline_lines, protocol, reference
from . import lanes_baseline_query, lanes_baseline_writing, lanes_baseline_intrinsic, lanes_baseline_subgrid
from . import lanes_baseline_gallery, lanes_baseline_floats
from .parsing_cases import case

PREFIXES = ("grid-lanes/baseline/", lanes_baseline_subgrid.PREFIX, lanes_baseline_intrinsic.PREFIX)


def flush(name):
    return name.startswith(lanes_baseline_floats.PREFIX) or (
        name.startswith(lanes_baseline_subgrid.PREFIX) and "-item-baseline-" in name)


def _panels(doc, styles, lanes):
    nodes = doc["nodes"]
    roots = [i for i, node in enumerate(nodes) if node["parent"] == -1]
    if not roots or roots[0] or len(roots) > 16:
        raise ValueError("unexpected baseline panel count")
    heading = None
    for i, end in zip(roots, [*roots[1:], len(nodes)], strict=True):
        wrapper = {}
        if nodes[i]["tag"] == "pre":
            if heading or end != i+1:
                raise ValueError("unknown heading content")
            heading = nodes[i]["text"], styles[i]
            continue
        if nodes[i]["tag"] != "div" or nodes[i]["text"].strip(reference.SPACE):
            raise ValueError("expected a baseline group")
        if i+2 < end and nodes[i+1]["tag"] == "pre" and nodes[i+1]["parent"] == i:
            if (heading or styles[i].keys() - {"height", "selected"} or "height" not in styles[i]
                    or nodes[i+2]["parent"] != i):
                raise ValueError("unexpected heading wrapper")
            wrapper = styles[i]
            heading = nodes[i+1]["text"], styles[i+1]
            i += 2
        if heading and (not heading[0].strip() or heading[1].keys() - {
                "selected", "font-family", "font-size", "white-space", "margin-top", "margin-bottom"}):
            raise ValueError("decorated or empty baseline heading")
        if styles[i].get("display") == "flex":
            if not heading and i+1 < end and styles[i+1].get("writing-mode") in lanes_baseline_writing.MODES:
                yield from lanes_baseline_writing.panels(doc, styles, i, end, lanes)
                continue
            row = lanes_baseline_flex.request(doc, styles, i, end, lanes)
        else:
            box = lanes_baseline_lines.grid(nodes, styles, i, end, False, lanes)
            template, children = box.pop("template"), box.pop("children")
            box.update(grid_profile=1, em=boxes.px(styles[i].get("font-size", "16px")))
            row = case(nodes[i]["line"], "reftest", template, "lane-baseline", context=box, children=children)
        yield (heading, wrapper, styles[i].get("margin-bottom"), styles[i].get("margin-left")), row
        heading = None
    if heading:
        raise ValueError("heading without a baseline panel")


def requests(doc, styles, other, css, ref):
    if "baseline_query" in other:
        raise ValueError("unexpected dynamic baseline reference")
    if "baseline_query" in doc:
        return [lanes_baseline_query.request(doc, styles, other, css, ref)]
    rows = []
    panels = lanes_baseline_intrinsic.panels if ref.startswith(lanes_baseline_intrinsic.PREFIX) else _panels
    if lanes_baseline_gallery.PATH.fullmatch(ref):
        panels = lanes_baseline_gallery.panels
    if ref.startswith(lanes_baseline_floats.PREFIX):
        panels = lanes_baseline_floats.panels
    for (head, row), (caption, target) in zip(panels(doc, styles, True), panels(other, css, False), strict=True):
        if head != caption or protocol.request(0, row) == protocol.request(0, target):
            raise ValueError("different captions or identical baseline requests")
        row.update(reference_case=target, reference=ref, panel_index=len(rows))
        rows.append(row)
    if not rows:
        raise ValueError("empty baseline gallery")
    return rows


def _frame(value):
    metrics, sep, data = value.partition(" : ")
    size = list(map(float, metrics.split()))
    if not sep or not data or len(size) != 2 or not all(math.isfinite(n) and n > 0 for n in size):
        raise ValueError("missing or malformed native baseline frame")
    return size, data


def compare(row, value, references, paint):
    try:
        if len(references) != 1 or references[0][0] != "ok":
            raise ValueError("missing baseline reference")
        size, actual = _frame(value)
        expected, target = _frame(references[0][1])
        if size != expected:
            return dict(status="failed", error="different baseline advances", frame=size, expected_frame=expected)
        if "orthogonal" in row:
            return lanes_baseline_writing.compare(row, size, actual, target)
        result = lanes_baseline_ink.compare(row, actual, target, paint)
        return dict(result, frame=size, expected_frame=expected)
    except (ValueError, OverflowError, IndexError) as error:
        return dict(status="failed", error=str(error))
