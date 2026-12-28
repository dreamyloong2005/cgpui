"""Non-fragmented wrap geometry, including CSS page-break no-effect tests."""
from math import isfinite
import re

from .geometry_text import text_fields
from .reference_strips_source import geometry, read
from .reference_tiles import Tiles
from .reference_tile_flow import decoration
from .reference_wrap_flow import appearance, reference
from .reference_source import local_pair

TARGET = re.compile(r"flexbox-(?:align-self-stretch-vert-002|break-request-(?:horiz|vert)-00[12][ab]|"
                    r"flex-(?:wrap-(?:horiz|vert)-00[12]|flow-00[12]))\.html")


def _native(node):
    style = dict(node["style"])
    font = style.pop("font", None)
    if style.get("display") != "flex" or font not in (None, "10px sans-serif"):
        raise ValueError("unexpected flow host")
    flow = style.pop("flex-flow", "")
    box, _, _ = geometry(dict(node, style=style), root=True)
    if flow:
        box["style"] += ";flex-flow:" + flow
    children = []
    for item in node["children"]:
        s = dict(item["style"])
        # A non-paged screen test checks that these declarations never force a
        # Flex line. Forward them to the native parser, not a JS/Python filter.
        breaks = {k: s.pop(k) for k in ("page-break-before", "page-break-after") if k in s}
        child, _, _ = geometry(dict(item, style=s))
        for k, v in breaks.items():
            if v not in ("auto", "avoid", "left", "right", "always"):
                raise ValueError("unexpected page break value")
            child["style"] += f";{k}:{v}"
        if font:
            child.update(text_fields({"text": item["label"]}, {"font-size": "10px", "font-family": "sans-serif"}))
        elif "label" in item:
            raise ValueError("undeclared numeric label font")
        children.append(child)
    return dict(box, children=children)


def collect(path, row, ref):
    try:
        test, control = local_pair(path, row, ref, lambda file, url: read(file, url, Tiles))
        if test.origin != control.origin:
            return []
        boxes, expected, identities = [], [], []
        paints, controls = [], []
        for host, target in zip(test.roots, control.roots, strict=True):
            if host["style"] == target["style"] == {"clear": "both"} and not (host["children"] or target["children"]):
                continue
            for key in ("float", "clear", "margin", "margin-bottom", "margin-right", "background", "font", "border"):
                if host["style"].get(key) != target["style"].get(key):
                    raise ValueError("unequal wrap host presentation")
            boxes.append(_native(host))
            outer, tiles = reference(target)
            paints.append(decoration(host["style"]))
            # Retain visible reference floats in paint order, even if several
            # identical items can occupy the same set of slots in any order.
            controls.append(dict(host=decoration(target["style"]), outer=outer, items=tiles.copy()))
            keys = list(map(appearance, host["children"]))
            frames = [outer]
            for key in keys:
                i = next((n for n, tile in enumerate(tiles) if tile[0] == key), None)
                if i is None:
                    raise ValueError("unmatched test item")
                frames.append(tiles.pop(i)[1])
            if tiles:
                raise ValueError("unmatched control item")
            identities.append(keys)
            expected.append(frames)
        if not boxes:
            return []
        return [dict(kind="reftest", name=path.name, reference=ref, boxes=boxes,
                     surface=dict(tiles=paints, wrap=True), tile_controls=controls,
                     identities=identities, expected=expected, comparison="wrap-border-boxes")]
    except (ValueError, KeyError, TypeError):
        return []


def compare(case, results):
    for actual, expected, keys in zip(results, case["expected"], case["identities"], strict=True):
        if len(actual) != 1 + len(keys) or any(len(r) != 4 or not all(map(isfinite, r)) for r in actual):
            raise ValueError("invalid wrap frames")
        # Three identical items in a column may fill the same three slots as
        # three left floats in another order. Distinct colors/labels stay bound.
        def tiles(rects):
            return sorted((tuple(key), tuple(rect)) for key, rect in zip(keys, rects[1:], strict=True))
        if actual[0] != expected[0] or tiles(actual) != tiles(expected):
            return dict(status="failed", actual=results)
    return dict(status="passed", actual=results)
