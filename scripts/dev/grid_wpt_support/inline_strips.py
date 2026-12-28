"""Native inline line boxes for nested subgrid placement diagrams."""
import math
import re

from . import boxes, float_diagrams, protocol, track_frames
from .parsing_cases import case

PATH = re.compile(r"subgrid/(?:placement-implicit-001|repeat-auto-fill-00[234])\.html")


def _strip(nodes, styles, wrapper):
    doc, body = wrapper
    if (not doc.keys() <= {"font-family", "font-size", "line-height", "background-color"} or
            doc.get("font-family") != "monospace" or doc.get("font-size") != "10px" or
            doc.get("line-height") not in ("0px", "10px") or
            body != dict(doc, **{"margin-" + s: "0px" for s in ("top", "right", "bottom", "left")})):
        raise ValueError("unknown inline subgrid line context")
    context = dict(available_width=800, em=boxes.px(doc["font-size"]), strut=boxes.px(doc["line-height"]))
    frames = []
    for first, row, (inline, vertical, space) in track_frames._frames(nodes, styles, nested_direction=True):
        if (not inline or "inline-grid-lanes" in row["declarations"] or frames and not space or
                row["context"].get("available_width") != context["available_width"] or
                row["context"].get("em") != context["em"]):
            raise ValueError("expected space-separated inline subgrids")
        frames.append(dict(row["context"], template=row["declarations"], children=row["children"],
                           space_before=bool(space), align_top=vertical == "top"))
    if not 2 <= len(frames) <= 100:
        raise ValueError("invalid inline strip length")
    return case(nodes[0]["line"], "reftest", property="inline-strips", context=context, children=frames)


def pair(nodes, styles, ref, ref_styles, name, flush, wrappers):
    if flush is not True or not all(wrappers) or any(len(w) != 2 for w in wrappers):
        raise ValueError("unexpected inline subgrid wrapper")
    if wrappers[0][0].get("background-color") != wrappers[1][0].get("background-color"):
        raise ValueError("inconsistent inline background")
    left, right = _strip(nodes, styles, wrappers[0]), _strip(ref, ref_styles, wrappers[1])
    a, b = left["children"], right["children"]
    if len(a) != len(b) or any(i == j for i, j in zip(a, b)) or protocol.request(0, left) == protocol.request(0, right):
        raise ValueError("missing or indistinguishable subgrid panels")
    return dict(left, reference=name, reference_case=right)


def _frame(line):
    from .reftest_paint import paint
    head, payload = line.split(":")
    metrics = list(map(float, head.split()))
    if (len(metrics) != 4 or not all(math.isfinite(x) and x >= 0 for x in metrics) or
            min(metrics[2:]) <= 0 or metrics[0] + metrics[2] > 800):
        raise ValueError("invalid inline origin or size")
    commands = paint(payload)
    if (not commands or not float_diagrams.contained(commands) or
            any(x+w > metrics[2] or y+h > metrics[3] for x, y, w, h, *_ in commands)):
        raise ValueError("empty or overflowing subgrid panel")
    return metrics, commands


def compare(row, value, references):
    try:
        if len(references) != 1 or references[0][0] != "ok":
            raise ValueError("no inline strip reference")
        a, b = value.splitlines(), references[0][1].splitlines()
        if not a or len(a) != len(row["children"]) or len(b) != len(a):
            raise ValueError("missing inline strip frame")
        frames = []
        for i, (actual, expected) in enumerate(zip(a, b, strict=True)):
            pos, ink = _frame(actual)
            target, wanted = _frame(expected)
            check = float_diagrams.compare(ink, wanted)
            if pos != target or check["status"] != "passed":
                return dict(check, status="failed", frame_index=i, actual=pos, expected_geometry=target)
            frames.append(pos)
        return dict(status="passed", frame_geometry=frames, differing_pixels=0)
    except ValueError as error:
        return dict(status="failed", error=str(error))
