"""Percentage children of stretched, scrolling Grid items in three writing modes."""
import math

from . import boxes, cascade, diagram, grid_panels, reference, viewport
from .layout_scroll_frames import CLASSIC, SCROLL
from .parsing_cases import case
from .reftest_header import caption
from .reftest_sources import fixture_input

PLAIN = "grid-items/percentage-size-subitems-001.html"
IMAGE = "grid-items/percentage-size-replaced-subitems-001.html"
NAMES = {PLAIN, IMAGE}
MARGIN = {"margin-"+d for d in reference.SIDES}
PADDING = {"padding-"+d for d in reference.SIDES}
BASE = MARGIN | reference.BORDER | {"selected"}
FRAME = BASE | {"display", "vertical-align"}
ITEM = BASE | PADDING | {"overflow-x", "overflow-y", "writing-mode", "background-color"}
LEAF = {"width", "height", "writing-mode", "selected"}


def _check(nodes, styles, index, test):
    frame, item, leaf = styles
    outer = {"grid-template-columns", "grid-template-rows"} if test else {"width", "height"}
    size = set() if test else {"width", "height", "box-sizing"}
    if (len(nodes) != 3 or [n["parent"] for n in nodes] != [-1, index, index+1] or
            [n["tag"] for n in nodes[:2]] != ["div", "div"] or not nodes[0].get("space_before") or
            any(n["text"].strip(reference.SPACE) or n.get("has_comment") for n in nodes) or
            frame.keys() - FRAME - outer or not outer <= frame.keys() or
            frame.get("display") != ("inline-grid" if test else "inline-block") or
            frame.get("vertical-align") != "top" or item.keys() - ITEM - size or not size <= item.keys() or
            not SCROLL.items() <= item.items() or not test and item["box-sizing"] != "border-box" or
            "background-color" not in item or not reference.color(item["background-color"]) or
            any(s.get("writing-mode") not in (None, "vertical-rl", "vertical-lr") for s in (item, leaf))):
        raise ValueError("unexpected scrolling item panel")
    for s in (frame, item):
        if not MARGIN <= s.keys() or any(boxes.px(s[k]) < 0 for k in MARGIN):
            raise ValueError("negative or missing panel margin")
        if any(s.get(f"border-{k}-style") != "solid" for k in reference.SIDES):
            raise ValueError("expected four solid borders")
    if leaf.get("width") != "100%" or leaf.get("height") != "100%":
        raise ValueError("expected two percentage dimensions")
    if nodes[-1]["tag"] == "img":
        if (leaf.keys() - LEAF - {"overflow-x", "overflow-y"} or
                any(leaf.get("overflow-"+s) != "clip" for s in "xy") or
                nodes[-1].get("image", {}).keys() != {
                    "image_width", "image_height", "image_r", "image_g", "image_b"}):
            raise ValueError("expected an opaque uniform block image")
    else:
        # An empty normal block has no line box, even when Ahem is specified.
        if (nodes[-1]["tag"] != "div" or leaf.keys() - LEAF - {"font-family", "font-size", "line-height",
                                                                 "background-color"} or
                not reference.color(leaf.get("background-color", "transparent"))):
            raise ValueError("unsupported percentage block")


def _edges(style, key):
    return [boxes.px(style.get(key.replace("*", d), "0px")) for d in reference.SIDES]


def _control(nodes, styles):
    # Ordinary inline-block reference. Calculate its border boxes from
    # authored calc() lengths and its own content sizes, never Grid tracks.
    frame, item, leaf = styles
    mt, mr, mb, ml = _edges(frame, "margin-*")
    border = t, r, b, l = _edges(frame, "border-*-width")
    width, height = (boxes.px(frame[k]) for k in ("width", "height"))
    w, h = width+l+r, height+t+b
    layers = reference.frame(frame, ml, mt, w, h, border)
    it, ir, ib, il = _edges(item, "margin-*")
    x, y = ml+l+il, mt+t+it
    iw = boxes.external_limit(item["width"], width)
    ih = boxes.external_limit(item["height"], height)
    if iw+il+ir != width or ih+it+ib != height:
        raise ValueError("the independent item does not fill its block")
    border = t, r, b, l = _edges(item, "border-*-width")
    layers.extend(reference.frame(item, x, y, iw, ih, border))
    cw = iw-l-r-CLASSIC["gutter_width"]
    ch = ih-t-b-CLASSIC["gutter_height"]
    client = [x+l, y+t, cw, ch, 1, 1]
    pt, pr, pb, pl = _edges(item, "padding-*")
    content = [x+l+pl, y+t+pt, cw-pl-pr, ch-pt-pb]
    if min(content[2:]) <= 0:
        raise ValueError("empty scrolling item")
    if "image" in nodes[2]:
        color = [nodes[2]["image"]["image_"+c] for c in "rgb"]
    else:
        color = reference.color(leaf["background-color"])
    layers.append(content+color)
    return dict(expected_frame=[w+ml+mr, h+mt+mb], expected_rectangles=layers, expected_client=client+content)


def _native(nodes, styles):
    frame, item, leaf = styles
    context = boxes.dimensions(frame, True)
    context.update({"margin_"+s: boxes.px(frame["margin-"+s]) for s in reference.SIDES})
    diagram.stroke(context, frame, True)
    inner = boxes.dimensions({k: v for k, v in item.items() if k not in SCROLL})
    paragraph = boxes.dimensions(leaf)
    inner.update(scrollable_x=True, scrollable_y=True, bar_width=CLASSIC["gutter_width"],
                 bar_height=CLASSIC["gutter_height"])
    diagram.stroke(inner, item, False)
    diagram.put_color(inner, "fill", reference.color(item["background-color"]))
    diagram.decorate(nodes[2], leaf, paragraph, False)
    for b, s in ((inner, item), (paragraph, leaf)):
        b["declarations"] = "writing-mode:" + s.get("writing-mode", "horizontal-tb")
    return case(nodes[0]["line"], "reftest", boxes.template(frame), "item-scroll",
                context=context, children=[inner, paragraph])


def requests(grid, name, ref, browser):
    docs = [fixture_input(n, grid, False) for n in (name, ref)]
    a, b = cascade.computed_styles(docs, browser)
    titles = []
    for doc, css in zip(docs, (a, b), strict=True):
        if (doc["images"] or len(css) != 28 or len(doc["nodes"]) != len(css) or
                css[0].get("wrapper") != [{}, {}] or viewport.origin(css, diagram=True) is not False):
            raise ValueError("unexpected scrolling panel document")
        titles.append(caption(doc["nodes"], css))
    if titles[0] != titles[1] or titles[0][1] != 1:
        raise ValueError("different panel headings")
    rows = []
    for i in range(1, len(a), 3):
        test, control = (doc["nodes"][i:i+3] for doc in docs)
        _check(test, a[i:i+3], i, True)
        _check(control, b[i:i+3], i, False)
        if any((tree[2]["tag"] == "img") != (name == IMAGE) for tree in (test, control)):
            raise ValueError("wrong percentage child type")
        row = _native(test, a[i:i+3])
        rows.append(row | _control(control, b[i:i+3]) | dict(panel_index=len(rows), reference=ref))
    return rows


def compare(row, value, references):
    header, sep, painted = value.partition(" | ")
    try:
        frame = list(map(float, header.split()))
        if not sep or references or len(frame) != 10 or not all(map(math.isfinite, frame)):
            raise ValueError("missing scroll client data")
        if frame != row["expected_client"]:
            return dict(status="failed", error="unexpected scrollport or child", client=frame)
        return grid_panels.compare(row, painted, []) | dict(client=frame, expected_client=row["expected_client"])
    except ValueError as error:
        return dict(status="failed", error=str(error))
