"""Grid alignment of buttons and PNGs against two normal inline lines."""
from hashlib import sha256
import math
import re

from . import boxes, cascade, diagram, glyph_paint, layout_grid_model, reference, viewport
from .parsing_cases import case
from .reftest_header import caption

NAME = "grid-items/grid-items-sizing-alignment-001.html"
REF = NAME.replace(".html", "-ref.html")
_DIGEST = {NAME: "da8bcce4aebed8778c717e81287baf50a1760fa85c5742f6ee9dd765b3194981",
           REF: "1bd045e0927052c5af99a46b586fba6b24736cd55d3885064ac282b035452bea"}
_ALIGN = {"justify-self", "align-self"}


def _source(grid, name):
    path = grid / name
    if sha256(path.read_bytes()).hexdigest() != _DIGEST.get(name):
        raise ValueError("unreviewed button alignment diagram")
    doc = layout_grid_model.ButtonDocument(path, grid)
    if doc.stack or doc.special or doc.loose_text or doc.executable:
        raise ValueError("unexpected button document")
    return dict(nodes=doc.nodes, css="\n".join(doc.css), selector="*", check_wrapper=True)


def _button(node, style, test, index):
    size = {"width", "height"} if index < 2 else {"vertical-align"}
    context = _ALIGN if test else size | {"display"}
    text = node["text"]
    if (not re.fullmatch(r"[A-Za-z]+(?: [A-Za-z]+)*(?: \(\d+x\d+\))?", text) or len(text) > 64 or
            style.get("box-sizing") != "border-box" or style.get("text-align") != "center" or
            style.get("font-family") != "Arial" or style.get("display", "block") != ("block" if test else "inline-block")
            or not context <= style.keys() or
            not test and index == 2 and style["vertical-align"] != "top" or
            any(style.get(f"border-{s}-style") != "outset" for s in reference.SIDES)):
        raise ValueError("unexpected button style")
    # Matching native button chrome requires equal UI styles *and* equal
    # allocated border boxes. The latter is measured alongside the ink.
    chrome = {k: v for k, v in style.items() if k not in context}
    b = boxes.dimensions({k: v for k, v in style.items() if k not in {"width", "height"}})
    diagram.put_color(b, "fill", reference.color(style["background-color"]))
    diagram.put_color(b, "ink", reference.color(style.get("color", "rgb(0, 0, 0)")))
    if not {"fill_r", "ink_r"} <= b.keys():
        raise ValueError("expected opaque button and text")
    b.update(text_em=boxes.px(style["font-size"]), paint_label=True)
    b.update({f"text_char_{i}": ord(ch) for i, ch in enumerate(text)})
    if not test and index < 2:
        b.update(control_width=boxes.px(style["width"]), control_height=boxes.px(style["height"]))
    return b, chrome


def _tree(doc, css, test):
    nodes = doc["nodes"]
    if (css[0].get("wrapper") != [{}, {}] or viewport.origin(css, diagram=True) is not False or
            [n["tag"] for n in nodes] != (["p", "div"]+["button"]*3+([] if test else ["br"])+["img"]*3)
            or [n["parent"] for n in nodes] != [-1, -1]+[1]*(len(nodes)-2)):
        raise ValueError("unexpected button alignment container")
    title, start = caption(nodes, css)
    if start != 1 or test and css[1].get("display") != "grid" or not test and css[1] != {"selected": True}:
        raise ValueError("expected one button or inline alignment container")
    if not test:
        offsets = nodes[1]["offsets"]
        if (offsets[0] != offsets[2] or offsets[4] != offsets[6] or
                css[5] != {"display": "inline", "selected": True}):
            raise ValueError("expected a single break between contiguous runs")
    children, chrome = [], []
    for i in range(3):
        b, style = _button(nodes[i+2], css[i+2], test, i)
        children.append(b)
        chrome.append(style)
    for i, (node, s) in enumerate(zip(nodes[-3:], css[-3:], strict=True)):
        if (s.get("display", "block") != ("block" if test else "inline") or
                s.get("vertical-align") != ("top" if not test and i != 1 else None) or
                s.keys() - {"display", "vertical-align", "overflow-x", "overflow-y", "selected"} -
                (_ALIGN if test else {"margin-right"} if i == 0 else set()) or
                node["image"].keys() != {"image_width", "image_height", "image_r", "image_g", "image_b"}):
            raise ValueError("expected three ordinary PNGs")
        item = boxes.dimensions(s)
        # ImageElement's content_rect excludes its width-contributing
        # margin. No background or border paints the external margin.
        diagram.decorate(node, {k: v for k, v in s.items() if k != "margin-right"}, item, False)
        children.append(item)
    ctx = dict(available_width=784)
    return title, chrome, case(nodes[1]["line"], "reftest", boxes.template(css[1]), "item-buttons",
                               context=ctx, children=children)


def pair(grid, name, ref, browser):
    if name != NAME or ref != REF:
        raise ValueError("unexpected button alignment control")
    a, b = (_source(grid, f) for f in (name, ref))
    left, right = cascade.computed_styles([a, b], browser)
    caption_a, chrome_a, actual = _tree(a, left, True)
    caption_b, chrome_b, target = _tree(b, right, False)
    if caption_a != caption_b or chrome_a != chrome_b:
        raise ValueError("unequal captions or UA button chrome")
    return actual | dict(reference=ref, reference_case=target)


def compare(row, data, refs):
    if len(refs) != 1 or refs[0][0] != "ok":
        return dict(status="failed", error="missing inline reference")
    head, _, paint = data.partition("|")
    other, _, expected = refs[0][1].partition("|")
    try:
        bounds = list(map(float, head.split()))
        if (head != other or len(bounds) != 12 or not all(map(math.isfinite, bounds)) or
                any(min(bounds[i+2:i+4]) <= 0 for i in (0, 4, 8))):
            raise ValueError
    except ValueError:
        return dict(status="failed", error="button border boxes differ", actual=head, reference_boxes=other)
    return glyph_paint.compare(row, paint, [("ok", expected)]) | dict(button_bounds=bounds)
