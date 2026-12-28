"""Absolute containing blocks and signed scrollBy against independent bordered blocks."""
from . import diagram, reference
from .reftest_header import DiagramFixture
from .scroll_paint import DX, DY, options

ABS = "abspos/positioned-grid-items-026.html"
SIGNED = "grid-overflow-001.html"
SCRIPTS = {SIGNED: "9e1f2508b3110a2941b13a1014121f6e0d2d54f3a13c673d27edfe1e64334675",
           "grid-overflow-001-ref.html": "7827c33af50daa94d5e448379a2699bd1c8bfc4ece90b000d9abdfd6d8a809e6"}
MARGIN = {"margin-"+k for k in reference.SIDES}
PADDING = {"padding-"+k for k in reference.SIDES}
WRAPPER = reference.BORDER | MARGIN | {"float"}
FRAME = {"width", "height", "position", "overflow-x", "overflow-y", "selected"}
INSET = {"position": "absolute", **{k: "0px" for k in reference.SIDES}}


class EdgeFixture(DiagramFixture):
    def handle_starttag(self, tag, attrs):
        super().handle_starttag(tag, attrs)
        if tag == "div" and dict(attrs).get("class") == "grid":
            # Equivalent to the hash-reviewed scrollBy loop, not inferred
            # from writing mode or from the match file's physical offsets.
            self.nodes[-1]["scroll_by"] = [-100 if "reverse-"+axis in dict(attrs) else 100 for axis in "xy"]


def _pair(nodes, a, ref, b):
    if (any(n["tag"] != "div" or n["text"].strip(reference.SPACE) or "image" in n for n in nodes+ref)
            or any(s.get("position") != "relative" or s.get("overflow-x") != "scroll"
                   or s.get("overflow-y") != "scroll" or not FRAME <= s.keys() for s in (a, b))
            or a.get("display") != "grid" or any(a.get(k) != b.get(k) for k in WRAPPER)):
        raise ValueError("different external borders or scroll frames")
    # An identical non-scrolling outer frame (margin, border and float)
    # is fully determined by its contents' measured padding box.
    diagram.stroke({}, a, True)
    return {k: v for k, v in a.items() if k not in WRAPPER}


def absolute(nodes, styles, ref, css):
    if (len(nodes) != 2 or len(ref) != 2 or any(t[0]["parent"] != -1 or t[1]["parent"] != 0
                                              for t in (nodes, ref))):
        raise ValueError("invalid abspos scroll diagram")
    root = _pair(nodes, styles[0], ref, css[0])
    if (root.keys() != FRAME | {"display"} or css[0].keys() - FRAME - reference.BORDER
            or css[1].keys() != INSET.keys() | {"background-color", "selected"}
            or styles[1].keys() - css[1].keys() - {"grid-row-start", "grid-column-start"}
            or any(s.get(k) != v for k, v in INSET.items() for s in (styles[1], css[1]))):
        raise ValueError("unsupported absolute scroll containing block")
    opts = options(root)
    row = diagram.request(nodes, [root, styles[1]], 0)
    row["context"].update(opts)
    w, h = (reference.length(css[0][k]) for k in ("width", "height"))
    cw, ch = w-DX, h-DY
    return row | dict(expected_frame=[w, h, 0, 0, cw, ch, cw, ch, 1, 1, 0, 0, 0],
                      expected_rectangles=reference.frame(css[1], 0, 0, cw, ch, [0]*4))


def _axes(style):
    # Without any text, sideways-lr is geometrically vertical-lr with
    # opposite inline progression. This applies to every descendant.
    style = dict(style)
    if style.get("writing-mode") == "sideways-lr":
        style["writing-mode"] = "vertical-lr"
        if style.pop("direction", None) != "rtl":
            style["direction"] = "rtl"
    if style.get("writing-mode") == "sideways-rl":
        style["writing-mode"] = "vertical-rl"
    return style


def _reference(nodes, styles):
    root, container, box, fill = styles
    mode = root.get("writing-mode")
    rtl = root.get("direction") == "rtl"
    rx = mode in ("vertical-rl", "sideways-rl") if mode else rtl
    ry = bool(mode) and (rtl != (mode == "sideways-lr"))
    common = {"width", "height", "selected", "direction", "writing-mode"}
    if (root.keys() - FRAME - WRAPPER - {"writing-mode", "direction"} or
            container.keys() - common - PADDING - {"position", "z-index"}
            or not PADDING <= container.keys() or not {"width", "height"} <= container.keys()
            or container.get("position") != "absolute" or container.get("z-index") != "-1"
            or any(s.keys() - common - reference.BORDER - {"box-sizing"} for s in (box, fill))
            or any(not {"width", "height"} <= s.keys() for s in (box, fill))
            or any("border-"+k+"-width" not in s for s in (box, fill) for k in reference.SIDES)
            or any(s.get("box-sizing") != "border-box" for s in (box, fill))
            or any(fill.get(k) != "100%" for k in ("width", "height"))
            or any(s.get(k) != root.get(k) for k in ("writing-mode", "direction") for s in styles[1:])):
        raise ValueError("unsupported scroll reference frame")
    w, h = (reference.length(root[k]) for k in ("width", "height"))
    cw, ch = w-DX, h-DY
    top, right, bottom, left = [reference.length(container["padding-"+k]) for k in reference.SIDES]
    sw = reference.length(container["width"]) + left + right
    sh = reference.length(container["height"]) + top + bottom
    delta_x, delta_y = nodes[0]["scroll_by"]
    x = max(cw-sw, min(0, delta_x)) if rx else min(sw-cw, max(0, delta_x))
    y = max(ch-sh, min(0, delta_y)) if ry else min(sh-ch, max(0, delta_y))
    gutter = DX if not mode and rtl else 0
    frame = [w, h, gutter, 0, cw, ch, sw, sh, 1, 1, 0, x, y]
    u, v = (reference.length(box[k]) for k in ("width", "height"))
    dx = cw-right-u if rx else left
    dy = ch-bottom-v if ry else top
    rects = []
    for style, l, t, a, b in [(box, dx, dy, u, v), (fill, 0, 0, cw, ch)]:
        edge = [reference.length(style["border-"+k+"-width"]) for k in reference.SIDES]
        for px, py, width, height, *ink in reference.frame(style, l-x, t-y, a, b, edge):
            x0, y0 = max(0, px), max(0, py)
            x1, y1 = min(cw, px+width), min(ch, py+height)
            if x1 > x0 and y1 > y0:
                rects.append([gutter+x0, y0, x1-x0, y1-y0, *ink])
    if not rects:
        raise ValueError("empty signed scroll reference")
    return dict(expected_frame=frame, expected_rectangles=rects)


def signed(nodes, styles, ref, css):
    if len(nodes) != 30 or len(ref) != 40:
        raise ValueError("missing direction variant")
    rows = []
    for k in range(10):
        i, j = 3*k, 4*k
        test, target = nodes[i:i+3], ref[j:j+4]
        root = _pair(test, styles[i], target, css[j])
        if ([n["parent"] for n in test] != [-1, i, i] or [n["parent"] for n in target] != [-1, j, j+1, j]
                or any("scroll_by" not in n for n in (test[0], target[0]))
                or root.keys() - FRAME - PADDING - {"display", "writing-mode", "direction",
                                                     "grid-template-columns", "grid-template-rows"}):
            raise ValueError("unknown scrollBy target")
        opts = options(root)
        tree = [dict(n, parent=0 if m else -1) for m, n in enumerate(test)]
        row = diagram.request(tree, [_axes(s) for s in (root, *styles[i+1:i+3])], 0)
        row["context"].update(opts, scroll_left=test[0]["scroll_by"][0], scroll_top=test[0]["scroll_by"][1])
        rows.append(row | _reference(target, css[j:j+4]))
    return rows
