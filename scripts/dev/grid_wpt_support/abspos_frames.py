"""Static, fixed and outlined positioning in ordinary CSS Grid."""
import re

from . import boxes, diagram, protocol, reference
from . import abspos_changes, abspos_static, abspos_writing
from .reftest_header import caption

FIXED = "abspos/grid-fixedpos-static-position-not-containing-block.html"
VIEWPORT = "abspos/positioned-grid-items-019.html"
RTL = "abspos/positioned-grid-items-025.html"
DEEP = "abspos/positioned-grid-descendant-containing-block-002.html"
OUTLINE = re.compile(r"abspos/positioned-grid-descendant-containing-block-0(?:08|09|10|12|13)\.html")
COLORS = {"black": [0, 0, 0], "red": [255, 0, 0], "blue": [0, 0, 255]}
MARGIN = {"margin-"+d for d in reference.SIDES}
BLOCK = {"width", "height", "selected", "background-color"}


def matches(name):
    return (name in (FIXED, VIEWPORT, RTL, DEEP) or OUTLINE.fullmatch(name)
            or name in abspos_changes.HASHES or name in abspos_writing.NAMES or abspos_static.PATH.fullmatch(name))


def _slice(nodes, start):
    result = []
    for n in nodes[start:]:
        if n["parent"] != -1 and n["parent"] < start:
            raise ValueError("child of caption outside paragraph")
        result.append(dict(n, parent=-1 if n["parent"] == -1 else n["parent"]-start))
    return result


def _outline(nodes, styles):
    if len(nodes) != 3:
        raise ValueError("expected three outlined boxes")
    inks, plain = [], []
    for n, s in zip(nodes, styles, strict=True):
        text = n["attrs"].get("style", "")
        match = re.findall(r"(?:^|;)\s*outline:\s*1px solid (black|red|blue)\s*;", text)
        if (len(match) != 1 or text.lower().count("outline") != 1 or s.get("outline-style") != "solid"
                or "\\" in text or "/*" in text):
            raise ValueError("unsupported outline width or color")
        inks.append(COLORS[match[0]])
        plain.append({k: v for k, v in s.items() if k != "outline-style"})
    return inks, plain


def _outlined(nodes, styles, ref, css):
    if [n["parent"] for n in nodes] != [-1, 0, 1] or [n["parent"] for n in ref] != [-1, 0, 0]:
        raise ValueError("invalid outline wrapper")
    inks, plain = _outline(nodes, styles)
    if (plain[0].get("position") != "relative" or "position" in plain[1]
            or plain[2].get("position") != "absolute" or any("z-index" in s for s in plain)):
        raise ValueError("unsupported outline stacking")
    row = diagram.request(nodes, plain, 0)
    middle, = row["children"]
    if not middle.get("block_anchor"):
        raise ValueError("missing static outline anchor")
    for box, rgb in zip((row["context"], middle, middle["children"][0]), inks, strict=True):
        diagram.put_color(box, "outline", rgb)
    colors, target = _outline(ref, css)
    layers = []
    for i, (s, ink) in enumerate(zip(target, colors, strict=True)):
        fields = {"position", "selected", "width", "height"}
        if i:
            fields.update(("left", "top"))
        if (s.keys()-{"background-color"} != fields or s["position"] != ("absolute" if i else "relative")):
            raise ValueError("expected positioned block with explicit dimensions")
        x, y = (8+reference.length(s.get(k, "0px")) for k in ("left", "top"))
        w, h = (reference.length(s[k]) for k in ("width", "height"))
        layers += reference.frame(s, x, y, w, h, [0]*4)
        layers.extend([[x-1, y-1, w+2, 1, *ink], [x+w, y, 1, h, *ink],
                       [x-1, y+h, w+2, 1, *ink], [x-1, y, 1, h, *ink]])
    return row | dict(property="abspos-outline", expected_rectangles=layers, held_tile=0)


def _fixed(nodes, styles, ref, css, viewport):
    if (len(nodes) != 2 or len(ref) != 2 or nodes[1]["parent"] != 0 or
            ref[1]["parent"] != (-1 if viewport else 0) or styles[1].get("position") != "fixed"):
        raise ValueError("unknown fixed positioning context")
    root, match = styles[0], css[int(viewport)]
    if (any(root.get(k) != match.get(k) for k in MARGIN) or
            any(s.get("display") not in ("grid", "inline-grid") for s in (root, match))):
        raise ValueError("mismatched Grid margins")

    def style(s):
        result = {k: v for k, v in s.items() if k not in MARGIN}
        if "width" not in s and s["display"] == "grid":
            result["width"] = f'{boxes.root_box(s, {})["width"]}px'
        return result

    item = dict(styles[1], position="absolute")
    row = diagram.request(nodes, [style(root), item], 0, {"viewport_cb": True})
    child = row["children"][0]
    child.pop("absolute")
    child.update(fixed=True, viewport_cb=True)
    if not viewport:
        other = diagram.request(ref, [style(match), css[1]], 0)
        if protocol.request(0, other) == protocol.request(0, row):
            raise ValueError("identical positioning requests")
        return row | dict(reference_case=other)
    fixed = css[0]
    if (fixed.keys() != BLOCK | {"position", "top", "left"} or fixed["position"] != "fixed"
            or root != match or any(root.get(k) != "50px" for k in MARGIN)
            or any(match.get("grid-template-"+k) != "50px 50px" for k in ("rows", "columns"))):
        raise ValueError("unsupported external fixed box")
    # Normalize the shared caption's vertical advance only for the Grid:
    # a fixed 50px box cannot overlap its 50px external left margin.
    row["context"].update(shift_x=58, shift_y=58)
    child.pop("viewport_cb")
    child.update(cb_x=-58, cb_y=-58, cb_width=800, cb_height=600, absolute=True)
    size = [reference.length(fixed[k]) for k in ("left", "top", "width", "height")]
    if size[0]+size[2] > 58:
        raise ValueError("fixed item may overlap the captioned Grid")
    border = [reference.length(match.get("border-"+d+"-width", "0px")) for d in reference.SIDES]
    padding = [reference.length(match.get("padding-"+d, "0px")) for d in reference.SIDES]
    w, h = (100+sum(border[k::2])+sum(padding[k::2]) for k in (1, 0))
    layers = reference.frame(match, 58, 58, w, h, border) + reference.frame(fixed, *size, [0]*4)
    return row | dict(expected_rectangles=layers, held_tile=0)


def requests(test, styles, ref, css, name, path):
    title, i = caption(test, styles)
    other, j = caption(ref, css)
    if title != other or any("image" in n for n in test+ref):
        raise ValueError("different absolute positioning captions")
    nodes, styles, ref, css = _slice(test, i), styles[i:], _slice(ref, j), css[j:]
    if path in abspos_writing.NAMES:
        return abspos_writing.panels(nodes, styles, ref, css, name, path)
    if abspos_static.PATH.fullmatch(path):
        return abspos_static.panels(nodes, styles, ref, css, name, path)
    if path in abspos_changes.HASHES:
        return abspos_changes.requests(nodes, styles, ref, css, name, path)
    if any(n["tag"] != "div" or n["text"].strip(reference.SPACE) for n in nodes+ref):
        raise ValueError("unexpected absolute descendant content")
    if OUTLINE.fullmatch(path):
        row = _outlined(nodes, styles, ref, css)
    elif path in (FIXED, VIEWPORT):
        row = _fixed(nodes, styles, ref, css, path == VIEWPORT)
    elif path == RTL:
        root = styles[0]
        if (root.get("position") != "absolute" or root.get("direction") != "rtl"
                or root.keys() & set(reference.SIDES) or not {"width", "height"} <= root.keys()):
            raise ValueError("unknown outer static offset")
        # Both auto insets and a definite-sized first block put its border
        # edge at the body origin. Keep its absolute containing block.
        row = diagram.request(nodes, [dict(root, position="relative"), *styles[1:]], 0)
        row["expected_rectangles"] = reference.rectangles(ref, css)
    elif path == DEEP:
        if ([n["parent"] for n in nodes] != [-1, 0, 1, 2, 3] or styles[2:4] != [{"selected": True}]*2
                or styles[4].get("position") != "absolute"):
            raise ValueError("decorated or positioned intermediate block")
        # Both zero-content wrappers are static and have no edges; the
        # hypothetical position in each is the original item's origin.
        row = diagram.request([*nodes[:2], dict(nodes[4], parent=1)], [*styles[:2], styles[4]], 0)
        row["expected_rectangles"] = reference.rectangles(ref, css)
    else:
        raise ValueError("unrecognized positioning test")
    return [row | dict(reference=name)]
