"""Image contributions whose final ink or stacking extent differs from their natural size."""
import re

from . import boxes, diagram, reference
from .parsing_cases import case

_CLIP = {"selected": True, "overflow-x": "clip", "overflow-y": "clip"}
_RGB = {"image_width", "image_height", "image_r", "image_g", "image_b"}


def _transparent(test, styles, i, flush):
    frame, leaf = styles[i:]
    if (test[i]["tag"] != "div" or test[i]["parent"] != -1 or test[-1]["parent"] != i or
            frame.keys() != {"selected", "display", "grid-template-rows", "background-color"} or
            frame["display"] != "inline-grid" or reference.length(frame["grid-template-rows"]) <= 0 or
            test[-1]["tag"] != "img" or test[-1]["image"].keys() != _RGB or
            leaf != _CLIP | {"align-self": "stretch", "opacity": "0"}):
        raise ValueError("unsupported transparent Grid image")
    content = [*styles[:-1], {k: v for k, v in leaf.items() if k != "opacity"}]
    result = diagram.request(test, content, i, flush=flush)
    result["children"][0]["opacity"] = 0
    return dict(result, property="image-alpha")


def _lanes(test, styles, i, flush):
    frame = styles[i]
    rows = "grid-template-rows" in frame
    tracks = "grid-template-rows" if rows else "grid-template-columns"
    axis = "height" if rows else "width"
    maximum = "max-" + axis
    if (frame.keys() != {"selected", "display", tracks, "row-gap", "column-gap", axis, "fit-tolerance"} or
            frame[tracks] != "repeat(auto-fill, auto)" or frame["fit-tolerance"] != "0px" or
            reference.length(frame[axis]) <= 0 or test[i]["tag"] != "div" or test[i]["parent"] != -1 or
            any(n["text"].strip(reference.SPACE) for n in test[i:]) or not 1 < len(test)-i <= 129):
        raise ValueError("unsupported responsive image lane")
    context = boxes.root_box(frame, {"width": "800px" if flush else "784px"})
    context.update(grid_profile=1, lane_images=True, lane_rows=rows)
    children = []
    for node, style in zip(test[i+1:], styles[i+1:], strict=True):
        if (node["parent"] != i or node["tag"] != "img" or node["image"].keys() != _RGB or
                not _CLIP.items() <= style.items() or
                style.keys() - _CLIP.keys() - {"aspect-ratio", axis, maximum} or
                not re.fullmatch(r"(?:auto )?[1-9]\d* / [1-9]\d*", style.get("aspect-ratio", "")) or
                style.get(axis) not in ("stretch", "100%") or
                (maximum in style and reference.length(style[maximum]) <= 0)):
            raise ValueError("unsupported responsive image sizing")
        leaf = boxes.dimensions(style)
        leaf["declarations"] = boxes.declarations(style, {"aspect-ratio", axis, maximum})
        diagram.decorate(node, style, leaf, False)
        children.append(leaf)
    css = boxes.template(frame) + ";fit-tolerance:" + frame["fit-tolerance"]
    return case(test[i]["line"], "reftest", css, context=context, children=children)


def request(test, styles, start, flush, lanes):
    if len(test) <= start+1 or not all("image" in n for n in test[start+1:]):
        return None
    if not lanes and len(test) == start+2 and styles[-1].get("opacity") == "0":
        return _transparent(test, styles, start, flush)
    if (lanes and styles[start].get("display") == "grid-lanes" and
            any("stretch" in s.values() or "aspect-ratio" in s and not s["aspect-ratio"].startswith("auto ")
                for s in styles[start+1:])):
        return _lanes(test, styles, start, flush)
    return None
