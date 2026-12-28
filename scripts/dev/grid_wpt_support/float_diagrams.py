"""Isolate independently painted, floated Grid diagrams with fixed-size frames.

Check the entire external flow on both sides first. The float positions
themselves aren't under test: dimensions, margins, and clearing breaks
must match. Compare each frame with surrounding space so that a negative
static-position offset is visible, even at the left of the first row.
"""
from . import boxes, diagram, images, pixels, protocol, reference, baseline_diagrams

INSET = 64
FRAME = ({"selected", "float", "width", "height", "background-color",
          "margin-bottom", "margin-right"} | reference.BORDER |
         {"padding-" + side for side in reference.SIDES})
LEAF = {"selected", "width", "height", "background-color"}


def matches(nodes, styles):
    if len(nodes) < 2 or len(nodes) != len(styles) or nodes[0]["parent"] != -1:
        return False
    if baseline_diagrams.matches(nodes, styles):
        return True
    if styles[0].get("float") == "left":
        return styles[0].get("display") == "grid" and len(nodes) >= 4
    return (nodes[1]["parent"] == 0 and styles[1].get("float") == "left"
            and styles[1].get("display") == "grid")


def contained(rectangles):
    return all(0 <= x <= x+w <= 800 and 0 <= y <= y+h <= 600
               for x, y, w, h, *_ in rectangles)


def compare(actual, expected):
    # Use an exact pixel lattice common to both drawings. No rounding
    # near half-pixels: an odd-length centered item may start at n + .5.
    for scale in (1, 2, 4, 8, 16):
        if all(float(n * scale).is_integer() for group in (actual, expected)
               for rect in group for n in rect[:4]):
            break
    else:
        raise ValueError("fractional paint outside exact tile lattice")
    def scaled(group):
        return [[x*scale, y*scale, w*scale, h*scale, *rgb] for x, y, w, h, *rgb in group]
    a, b = scaled(actual), scaled(expected)
    w, h = 800 * scale, 600 * scale
    if not pixels.compare([], b, w, h)["differing_pixels"]:
        return dict(status="failed", error="empty float reference")
    # White and transparent differ over another tile. A second matte
    # verifies coverage as well as color.
    result = pixels.compare(a, b, w, h)
    if result["status"] == "passed":
        matte = [[0, 0, w, h, 0, 0, 0]]
        result = pixels.compare(matte + a, matte + b, w, h)
        if result["status"] == "failed":
            result["matte"] = "black"
    return dict(result, actual=actual, expected_rectangles=expected, comparison_scale=scale)


def _fixed(style):
    pair = [reference.length(style.get(k, "0px")) for k in ("width", "height")]
    if not all(n > 0 and n.is_integer() for n in pair):
        raise ValueError("expected positive integer float diagram dimensions")
    return pair


def _frame(style, native):
    fields = FRAME | (boxes.GRID | {"position"} if native else set())
    if (style.keys() - fields or style.get("float") != "left" or
            style.get("position", "static") not in ("static", "relative") or
            native and style.get("display") != "grid"):
        raise ValueError("unsupported float diagram frame")
    w, h = _fixed(style)
    border = [reference.length(style.get(f"border-{s}-width", "0px")) for s in reference.SIDES]
    t, r, b, l = [n + reference.length(style.get("padding-" + s, "0px"))
                  for n, s in zip(border, reference.SIDES, strict=True)]
    right = reference.length(style.get("margin-right", "0px"))
    bottom = reference.length(style.get("margin-bottom", "0px"))
    if min(right, bottom) < 0:
        raise ValueError("negative float margin")
    return (w+l+r, h+t+b, right, bottom), (l, t), border


def _image_style(style):
    for axis in "xy":
        if style.get("overflow-" + axis, "clip") != "clip":
            raise ValueError("unsupported floated image overflow")
    return {k: v for k, v in style.items() if k not in {"overflow-x", "overflow-y"}}


def _reference(frame, child, geometry, node):
    (w, h, *_), (left, top), border = geometry
    layers = reference.frame(frame, INSET, INSET, w, h, border)
    image = "image" in node
    if image:
        child = _image_style(child)
    fields = {"selected"} if image else LEAF
    if child.keys() - fields - {"margin-left", "margin-top"}:
        raise ValueError("unsupported reference float child")
    x = INSET + left + reference.length(child.get("margin-left", "0px"))
    y = INSET + top + reference.length(child.get("margin-top", "0px"))
    # A float establishes a block formatting context. The single child's
    # margins don't collapse with it or change its fixed outer dimensions.
    if image:
        glyph = [[x+dx, y+dy, *rect] for dx, dy, *rect in images.reference(node, {})]
    else:
        glyph = reference.frame(child, x, y, *_fixed(child), [0] * 4)
    if not layers or not glyph or not contained(layers + glyph):
        raise ValueError("missing or clipped float reference paint")
    return layers + glyph


def _native(nodes, style, child):
    image = "image" in nodes[1]
    if image:
        child = _image_style(child)
    fields = {"selected"} if image else LEAF
    if (child.keys() - fields - boxes.ITEM - {"position", "direction", "writing-mode"} or
            child.get("position") != "absolute"):
        raise ValueError("unsupported Grid float child")
    if not image:
        _fixed(child)
        if not reference.color(child.get("background-color", "transparent")):
            raise ValueError("missing Grid float child paint")
    local = [dict(node, parent=i-1) for i, node in enumerate(nodes)]
    # These properties position the frame in the containing block, never
    # its child. All track, writing mode, inset and alignment calculations
    # inside the frame are performed by CGPUI.
    root = {k: v for k, v in style.items() if k not in ("float", "margin-bottom", "margin-right")}
    result = diagram.request(local, [root, child], 0)
    result["context"].update(shift_x=INSET, shift_y=INSET)
    return result


def _check_disjoint(occupied, rects, x, y):
    # Conservative painted envelopes at the minimum clearance. An extra
    # line-box strut on a clearing break can only move later rows down.
    left = x + min(r[0] for r in rects)
    top = y + min(r[1] for r in rects)
    right = x + max(r[0] + r[2] for r in rects)
    bottom = y + max(r[1] + r[3] for r in rects)
    for l, t, r, b in occupied:
        if max(l, left) < min(r, right) and max(t, top) < min(b, bottom):
            raise ValueError("overlapping floated reference paint")
    occupied.append((left, top, right, bottom))


def requests(test, styles, ref, ref_styles, name):
    if baseline_diagrams.matches(test, styles):
        return baseline_diagrams.requests(test, styles, ref, ref_styles, name)
    if not len(test) == len(styles) == len(ref) == len(ref_styles):
        raise ValueError("unequal float diagram trees")
    for a, b in zip(test, ref, strict=True):
        if a["parent"] != b["parent"] or a["tag"] != b["tag"]:
            raise ValueError("unequal float diagram structures")
        for node in (a, b):
            if (("image" in node) != (node["tag"] == "img") or
                    node["text"].strip(reference.SPACE + "\0")):
                raise ValueError("unsupported text or image in float diagram")

    results, occupied = [], []
    # CSS2 Appendix E: when each float is positioned at z-index:auto, its
    # background and sole positioned child paint in tree order, matching
    # the reference float + in-flow child order even across overlaps. With
    # static floats the abspos children instead paint after all backgrounds.
    positioned = all(s.get("position") == "relative" for s in styles if "float" in s)
    i = x = y = row = 0
    wrapper = -1
    while i < len(test):
        node = test[i]
        a, b = styles[i], ref_styles[i]
        if node["parent"] == -1 and not a.get("float") and node["tag"] != "br":
            if node["tag"] != "div" or (a.keys() | b.keys()) - {"selected"}:
                raise ValueError("unsupported float wrapper")
            wrapper = i
            i += 1
            continue
        if node["parent"] != wrapper:
            raise ValueError("unknown floated formatting context")
        if node["tag"] == "br":
            if (a != b or a.keys() - {"selected", "display", "clear"} or
                    a.get("display") != "inline" or a.get("clear") != "both"):
                raise ValueError("unsupported clearing break")
            x, y, row = 0, y + row, 0
            i += 1
            continue
        if (node["tag"] != "div" or i+1 == len(test) or
                test[i+1]["parent"] != i or test[i+1]["tag"] not in {"div", "img"}):
            raise ValueError("expected a floated frame with a single child")
        frame, _, _ = _frame(a, True)
        grid_ref = b.get("display") == "grid"
        geometry = _frame(b, grid_ref)
        w, h, right, bottom = frame
        if frame != geometry[0] or x+w+right > 784:
            raise ValueError("mismatched or possibly wrapped floats")
        result = _native(test[i:i+2], a, styles[i+1])
        # Tile translation only affects paint. Retain the viewport relative
        # to the float at the same minimum clearance used for disjointness.
        child, = result["children"]
        if child.pop("viewport_cb", False):
            child.update(cb_x=-8-x, cb_y=-8-y, cb_width=800, cb_height=600)
        result.update(reference=name, float_tile=len(results))
        if grid_ref:
            if not positioned or b.get("position") != "relative":
                raise ValueError("ambiguous floating Grid paint order")
            target = _native(ref[i:i+2], b, ref_styles[i+1])
            if protocol.request(0, result) == protocol.request(0, target):
                raise ValueError("indistinguishable native float frame requests")
            result["reference_case"] = target
        else:
            expected = _reference(b, ref_styles[i+1], geometry, ref[i+1])
            if not positioned:
                _check_disjoint(occupied, expected, x, y)
            result.update(expected_rectangles=expected)
        results.append(result)
        row = max(row, h+bottom)
        x += w+right
        i += 2
    if not results:
        raise ValueError("empty float diagrams")
    return results
