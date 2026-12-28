"""Exact command equivalence for a single independently laid out bitmap.

Both documents draw the same authenticated source, unmodified with the
same default sampling on a blank page. Compare the actual image commands
without inventing reference colors or quantizing either destination.
"""
import math
import re

from . import external_assets, reference
from .parsing_cases import case


def _request(node, style, lanes):
    size_keys = ("contain-intrinsic-width", "contain-intrinsic-height") if lanes else ("width", "height")
    required = {"overflow-x": "clip", "overflow-y": "clip", "display": "grid-lanes" if lanes else "inline"}
    if lanes:
        required["contain"] = "size"
    image = node.get("image", {})
    if (node["tag"] != "img" or node["text"] or node["parent"] != -1 or
            node["attrs"].keys() - {"id", "class", "style"} or
            image.keys() != {"image_width", "image_height", "asset_sha256"} or
            image["asset_sha256"] not in external_assets.IMAGES.values() or
            {k: v for k, v in style.items() if k not in ("selected", *size_keys)} != required or
            not all(re.fullmatch(r"\d+(?:\.\d+)?px", style.get(k, "")) for k in size_keys)):
        raise ValueError("unsupported contained bitmap or paint context")
    context = dict(grid_profile=1, declarations=image["asset_sha256"],
                   bitmap_width=image["image_width"], bitmap_height=image["image_height"])
    x, y = (reference.length(style[k]) for k in size_keys)
    if lanes:
        context.update(inner_width=x, inner_height=y)
        return case(node["line"], "reftest", "display:grid-lanes", "lane-bitmap", context=context)
    if not (0 < x <= 784 and 20 <= y <= 584):
        raise ValueError("bitmap reference exceeds viewport or inline origin is uncertain")
    context.update(width=x, height=y)
    return case(node["line"], "reftest", "", "bitmap-reference", context=context)


def pair(test, styles, ref, ref_styles, name):
    if not all(len(v) == 1 for v in (test, styles, ref, ref_styles)):
        raise ValueError("expected one image per document")
    target = _request(ref[0], ref_styles[0], False)
    check = _request(test[0], styles[0], True)
    if test[0]["image"] != ref[0]["image"]:
        raise ValueError("different bitmap sources")
    return dict(check, reference_case=target, reference=name)


def _command(value, context, sources):
    fields = value.split()
    if (len(fields) != 5 or not re.fullmatch("[0-9a-f]{64}", fields[0]) or fields[0] != context["declarations"] or
            fields[0] not in sources):
        raise ValueError("missing or modified bitmap command")
    rect = list(map(float, fields[1:]))
    if not all(map(math.isfinite, rect)) or rect[2] <= 0 or rect[3] <= 0:
        raise ValueError("invalid bitmap destination")
    return dict(sha256=fields[0], rect=rect)


def compare(check, value, references):
    target = check.get("reference_case")
    if (not target or len(references) != 1 or references[0][0] != "ok" or
            target.get("property") != "bitmap-reference"):
        return dict(status="failed", error="missing native bitmap reference")
    context = target["context"]
    try:
        sources = external_assets.IMAGES.values()
        if check.get("property") == "model-nested-image":
            sources = {context["declarations"]}
        actual = _command(value, check["context"], sources)
        expected = _command(references[0][1], context, sources)
    except ValueError as error:
        return dict(status="failed", error=str(error))
    if expected["rect"] != [0, 0, context["width"], context["height"]]:
        return dict(status="failed", error="bitmap reference disagrees with its CSS")
    return dict(status="passed" if actual == expected else "failed", actual=actual,
                reference_paint=expected, comparison="identical unmodified native bitmap commands")
