"""Retained min-content canvas reflow after changing a definite block size."""
import math
import re

from . import boxes, diagram, protocol
from .parsing_cases import case
from .reftest_edges import Document
from .reftest_resize import PROGRAM

PATH = re.compile(r"grid-lanes/intrinsic-sizing/grid-lanes-intrinsic-size-dynamic-block-size-"
                  r"(?:column|row|ref)\.html")


def source(path, grid):
    doc = Document(path, grid)
    if (doc.stack or doc.special or doc.loose_text or doc.css or any(doc.document_attrs.values()) or
            doc.scripts_seen != 1 or len(doc.scripts) != 1 or not (change := PROGRAM.fullmatch(doc.scripts[0])) or
            change[1] != "height" or len(doc.nodes) != 3):
        raise ValueError("expected one literal height assignment after offsetTop")
    for i, (node, tag, keys) in enumerate(zip(doc.nodes, ("div", "div", "canvas"),
            ({"style", "id"}, {"style"}, {"style", "width", "height"}), strict=True)):
        attrs = node["attrs"]
        if (node["tag"] != tag or node["parent"] != i-1 or node["text"].strip() or attrs.keys() != keys or
                not re.fullmatch(r"[\w\s:;%-]+", attrs["style"]) or i == 0 and attrs["id"] != "target"):
            raise ValueError("unexpected retained canvas tree")
    return dict(selector="*", css="", nodes=doc.nodes, images={}, check_wrapper=True, canvas_resize=change[2])


def _request(nodes, styles, change, lanes):
    frame, root, canvas = styles
    child = nodes[-1]["image"]
    tracks = {"grid-template-columns", "grid-template-rows"} & root.keys()
    display = "inline-grid-lanes" if lanes else "inline-grid"
    if (frame.keys() - {"width", "height", "selected"} or
            root.keys() - {"display", "width", "height", "background-color", "selected"} - tracks or
            len(tracks) != 1 or root[next(iter(tracks))] != "auto" or root.get("display") != display or
            root.get("width") != "min-content" or root.get("height") != "100%" or not child.get("image_canvas") or
            canvas.keys() - {"height", "overflow-x", "overflow-y", "aspect-ratio", "selected"} or
            canvas.get("height") != "100%" or any(canvas.get("overflow-"+d) != "clip" for d in "xy") or
            canvas.get("aspect-ratio") != f'auto {child["image_width"]} / {child["image_height"]}'):
        raise ValueError("unsupported inline canvas style")
    before, after, width = map(boxes.px, (frame.get("height", ""), change, frame.get("width", "")))
    if before == after or not (0 < min(before, after) <= max(before, after) < 584 and 0 < width <= 784):
        raise ValueError("invalid canvas containing block resize")
    context = dict(initial_height=before, final_height=after, available_width=width)
    if lanes:
        context.update(grid_profile=1, lane_rows="grid-template-rows" in tracks)
    diagram.decorate(nodes[1], {"background-color": root.get("background-color", "")}, context, True)
    if "fill_r" not in context:
        raise ValueError("expected visible canvas host background")
    image = child | {"declarations": boxes.declarations(canvas, {"height", "aspect-ratio"})}
    return case(nodes[1]["line"], "reftest", boxes.template(root),
                context=context, children=[image], property="lane-canvas")


def pair(nodes, styles, ref, ref_styles, name, change, other):
    if not change or change != other or styles[0] != ref_styles[0]:
        raise ValueError("different canvas resize programs")
    actual = _request(nodes, styles, change, True)
    target = _request(ref, ref_styles, other, False)
    actual.update(reference=name, reference_case=target)
    return actual


def _frames(request, value):
    context = request["context"]
    first, last = value.split(" | ")
    ink = [context["fill_"+k] for k in "rgb"]
    frames = [list(map(float, s.split())) for s in (first, last)]
    for data, key in zip(frames, ("initial_height", "final_height"), strict=True):
        if (len(data) != 7 or data[:2] != [0, 0] or not (0 < data[2] <= context["available_width"]) or
                data[3:] != [context[key], *ink] or not all(map(math.isfinite, data))):
            raise ValueError("expected exactly one visible native inline-grid fill per flush")
    if frames[0][2] == frames[1][2]:
        raise ValueError("stale intrinsic inline size after block size mutation")
    return frames


def compare(request, value, references):
    target = request.get("reference_case")
    if (not target or len(references) != 1 or references[0][0] != "ok" or
            protocol.request(0, request) == protocol.request(0, target)):
        return dict(status="failed", error="expected independent retained canvas layouts")
    try:
        actual = _frames(request, value)
        expected = _frames(target, references[0][1])
    except ValueError as error:
        return dict(status="failed", error=str(error))
    info = dict(comparison="native canvas host paint before and after resize",
                actual_frames=actual, reference_frames=expected)
    if actual != expected:
        return info | dict(status="failed", error="different intrinsic canvas sizing")
    return info | dict(status="passed", differing_pixels=0)
