"""Paired fixed captions above native Grid and independently sized reference boxes."""
import re

from . import boxes, diagram, pixels, protocol, reference

_PAINT = {"selected", "color", "background-color"} | {"border-" + s + "-color" for s in reference.SIDES}
_GRID = {"display", "grid-template-columns", "grid-template-rows"}
_ITEM = {"z-index", "grid-column-start", "grid-column-end", "grid-row-start", "grid-row-end"}


def matches(nodes, styles):
    return (len(styles) == len(nodes) >= 3 and nodes[0]["tag"] == "p" and
            "height" in styles[0] and styles[1].get("display") == "grid")


def _check(nodes, styles):
    if len(nodes) != len(styles) or len(nodes) < 3:
        raise ValueError("incomplete titled diagram")
    header, style = nodes[0], styles[0]
    # A plain, identical block precedes each diagram. No decorated,
    # negative, positioned or clipped caption can enter this host.
    margins = {"margin-" + s for s in reference.SIDES}
    if (header["tag"] != "p" or header["parent"] != -1 or header.get("offsets") or
            not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9 ,.]{0,63}", header["text"]) or
            style.keys() - {"selected", "height"} != margins or
            not 40 <= boxes.px(style.get("height", "")) <= 80 or
            any(not re.fullmatch(r"\d+px", v) for k, v in style.items() if k != "selected") or
            any(boxes.px(style[k]) > 32 for k in margins)):
        raise ValueError("unsupported fixed heading")
    if (nodes[1]["parent"] != -1 or nodes[1]["text"].strip(reference.SPACE) or
            any(n["tag"] != "div" or "image" in n for n in nodes[1:]) or
            any(not 1 <= n["parent"] < i for i, n in enumerate(nodes[2:], 2))):
        raise ValueError("expected one titled block tree")


def _test(nodes, styles):
    clean = [dict(s) for s in styles]
    for i, (n, s) in enumerate(zip(nodes[1:], clean[1:], strict=True), 1):
        grid = s.get("display") == "grid"
        fields = _PAINT | (_GRID if grid else set())
        if i == 1:
            if not grid or boxes.px(s.get("width", "")) <= 0:
                raise ValueError("expected a definite width Grid")
            fields |= {"width", "height"}
        elif styles[n["parent"]].get("display") == "grid":
            fields |= _ITEM
        else:
            fields |= {"width", "height"}  # already checked as its parent's sole child
        if s.keys() - fields:
            raise ValueError("unsupported titled Grid contents")
        if grid and n["text"].strip(reference.SPACE):
            raise ValueError("unexpected direct Grid text")
        if grid or not n.get("offsets"):
            continue
        # A single marginless, undecorated block without wrapping or
        # baseline alignment has the same sizing in a one-cell grid.
        if len(n["offsets"]) != 1 or n["text"].strip(reference.SPACE) or i+1 >= len(nodes):
            raise ValueError("mixed Grid item contents")
        leaf, child = nodes[i+1], clean[i+1]
        axis = "width" if "width" in child else "height"
        if (leaf["parent"] != i or leaf.get("offsets") or leaf["text"].strip(reference.SPACE) != "\xa0"
                or child.keys() - {"selected", axis} or boxes.px(child.get(axis, "")) <= 0):
            raise ValueError("unsupported nested block")
        s["display"] = "grid"
    return clean


def _floats(nodes, styles):
    # Each left float has a definite width and one unbreakable run.
    # Its left edge is the sum of preceding float widths on that line.
    # A clear moves below the tallest such box (measured by native text).
    root = styles[1]
    if (root.keys() - _PAINT - {"width", "position"} or "background-color" in root or
            root.get("position") not in (None, "relative")):
        raise ValueError("unsupported float reference frame")
    room = boxes.px(root.get("width", ""))
    clean = [styles[0], dict(root, display="grid")]
    row, left = 1, 0
    for node, s in zip(nodes[2:], styles[2:], strict=True):
        if (node["parent"] != 1 or s.keys() - _PAINT - {"width", "float", "clear"} or
                s.get("float") != "left" or s.get("clear") not in (None, "both") or
                not re.fullmatch(r"[A-Za-z0-9]+|\xa0", node["text"].strip(reference.SPACE))):
            raise ValueError("unsupported float reference contents")
        if "clear" in s and left:
            left, row = 0, row+1
        width = boxes.px(s.get("width", ""))
        if width <= 0 or left+width > room or not width.is_integer():
            raise ValueError("wrapping reference float")
        style = {k: v for k, v in s.items() if k not in ("float", "clear")}
        style.update({"grid-column-start": "1", "grid-row-start": str(row),
                      "margin-left": f"{left:g}px", "justify-self": "start", "align-self": "start"})
        clean.append(style)
        left += width
    return clean


def _request(nodes, styles):
    # Keep every NBSP as a real unbreakable line. Its width and normal
    # line height are measured by CGPUI; the space draws no glyph ink.
    clean, spaces = list(nodes), set()
    for i, n in enumerate(nodes[2:], 2):
        if n["text"].strip(reference.SPACE) == "\xa0":
            clean[i] = dict(n, text="")
            spaces.add(i)
    result = diagram.request(clean, styles, 1, flush=True)

    def walk(items):
        for item in items:
            yield item
            yield from walk(item.get("children", []))

    for i, box in zip(range(2, len(nodes)), walk(result["children"]), strict=True):
        if i in spaces:
            box.update(text_char_0=160, text_em=16)
            if "default_family" in nodes[i]:
                box["default_family"] = nodes[i]["default_family"]
    return result


def pair(nodes, styles, ref, ref_styles, name, flush):
    _check(nodes, styles)
    _check(ref, ref_styles)
    if flush is not True or styles[0] != ref_styles[0] or nodes[0]["text"] != ref[0]["text"]:
        raise ValueError("different fixed explanatory headings or viewport")
    result = _request(nodes, _test(nodes, styles))
    result.update(reference=name, backdrop=[])
    if "float" in ref_styles[2]:
        target = _request(ref, _floats(ref, ref_styles))
        if protocol.request(0, result) == protocol.request(0, target):
            raise ValueError("indistinguishable titled Grid requests")
        result.update(reference_case=target)
    else:
        expected = reference.rectangles(ref, ref_styles, flush=flush)
        if not pixels.compare([], expected)["differing_pixels"]:
            raise ValueError("blank titled reference")
        result.update(expected_rectangles=expected)
    return result
