"""Grid items with block descendants, a solid outline or whitespace around a leaf."""
import re

from . import boxes, cascade, diagram, geometry, protocol, reference, viewport
from .parsing_cases import case
from .reftest_header import caption
from .reftest_sources import fixture_input

ABSOLUTE = "grid-items/grid-item-containing-block-004.html"
MINIMUM = "grid-items/percentage-size-subitems-002.html"
OUTLINE = "grid-items/grid-item-border-padding-002.html"
SPACE = "grid-items/whitespace-in-grid-item-001.html"
NAMES = {ABSOLUTE, MINIMUM, OUTLINE, SPACE}
_PAINT = {"selected", "background-color"}


def _tree(doc, styles):
    nodes = doc["nodes"]
    if (doc["images"] or styles[0].get("wrapper") != [{}, {}] or
            viewport.origin(styles, diagram=True) is not False):
        raise ValueError("unexpected item frame viewport")
    heading, start = caption(nodes, styles)
    tree = [dict(n, parent=n["parent"]-start if n["parent"] >= 0 else -1) for n in nodes[start:]]
    if (not tree or any(n["tag"] != "div" or n["text"].strip(reference.SPACE) or n.get("has_comment") or
                        n["parent"] < (0 if i else -1) for i, n in enumerate(tree))):
        raise ValueError("expected one inert tree of empty blocks")
    return heading, tree, styles[start:]


def _outline(doc, nodes, styles):
    source = doc["css"] + " ".join(n["attrs"].get("style", "") for n in nodes)
    if ([n["parent"] for n in nodes] != [-1, 0] or source.lower().count("outline") != 1 or
            not re.search(r"\boutline:\s*1px solid black;", source) or
            any(s in source for s in ("/*", "\\", "@")) or styles[0].get("outline-style") != "solid"):
        raise ValueError("expected one outside black 1px outline")
    return [{k: v for k, v in styles[0].items() if k != "outline-style"}, styles[1]]


def _framed(test, nodes, styles, ref, target, css):
    root, item = _outline(test, nodes, styles)
    block, child = _outline(ref, target, css)
    result = diagram.request(nodes, [root, item], 0)
    diagram.put_color(result["context"], "outline", (0, 0, 0))
    expected = reference.rectangles(target, [block, child])
    if (not expected or block.keys() - {"selected", "width", "height"} -
            {"padding-" + side for side in reference.SIDES} or
            not {"width", "height"} <= block.keys()):
        raise ValueError("unsupported outlined block reference")
    def extent(axis):
        return boxes.px(block[axis]) + sum(boxes.px(block.get("padding-"+s, "0px")) for s in boxes.SIDES[axis])
    w, h = extent("width"), extent("height")
    # Include all four exterior strips and keep the top and left strips
    # inside the tile using the normal body inset on both sides.
    expected.extend([x, y, dx, dy, 0, 0, 0] for x, y, dx, dy in
                    ((-1, -1, w+2, 1), (w, 0, 1, h), (-1, h, w+2, 1), (-1, 0, 1, h)))
    result["context"].update(shift_x=8, shift_y=8)
    inset = [[x+8, y+8, *rest] for x, y, *rest in expected]
    return result | dict(property="item-outline", held_tile=0, expected_rectangles=inset)


def _fixed(nodes, styles):
    root, *rest = styles
    absolute = root.get("position") == "absolute"
    if (root.get("display") != "grid" or [n["parent"] for n in nodes] != ([-1, 0, 1] if absolute else [-1, 0, 1, 0])):
        raise ValueError("unexpected block hierarchy")
    if absolute:
        # All four insets are auto and there are no margins. Static position
        # is the block immediately after the matched heading on both sides.
        if (set(root) != {"display", "position", "width", "height", "grid-template-columns",
                          "grid-template-rows", "selected"} or
                not all(boxes.px(root[k]) > 0 for k in ("width", "height")) or
                any(s.keys() - _PAINT != {"width", "height"} for s in rest)):
            raise ValueError("unknown absolute Grid static position")
        result = diagram.request(nodes, [{k: v for k, v in root.items() if k != "position"}, *rest], 0)
        result["context"].update(absolute=True)
        return result
    first, leaf, sibling = rest
    if (set(root) != {"display", "grid-template-columns", "selected"} or
            first.keys() - {"selected"} != {"min-height"} or set(leaf) != _PAINT | {"height"} or
            leaf["height"] != "100%" or sibling.keys() - {"selected"} != {"height"}):
        raise ValueError("unsupported percentage-height block")
    b = boxes.dimensions(leaf)
    diagram.decorate(nodes[2], leaf, b, False)
    return case(nodes[0]["line"], "reftest", boxes.template(root), "item-subblock",
                context=boxes.root_box(root, {}), children=[boxes.dimensions(first), b, boxes.dimensions(sibling)])


def _spaces(nodes, styles, pre):
    if len(nodes) != 2 or nodes[1]["parent"] != 0 or nodes[1]["text"] or len(nodes[0].get("offsets", [])) != 1:
        raise ValueError("expected an empty Grid item surrounded by whitespace")
    plain = [{k: v for k, v in s.items() if k != "white-space"} for s in styles]
    if (any(s.get("white-space") != ("pre" if pre else None) for s in styles) or
            set(plain[0]) != _PAINT | {"display"} or set(plain[1]) != _PAINT | {"width", "height"} or
            plain[1]["height"] != "100%" or any(not reference.color(s["background-color"]) for s in plain)):
        raise ValueError("unexpected whitespace-only Grid")
    row = diagram.request(nodes, plain, 0)
    row["context"]["pre"] = pre
    index, = nodes[0]["offsets"]
    text = nodes[0]["text"]
    if not 0 < index < len(text):
        raise ValueError("missing adjacent whitespace")
    return row | dict(property="item-space", underlying=text[:index], to=text[index:])


def pair(grid, name, ref, browser):
    test, match = (fixture_input(p, grid, False) for p in (name, ref))
    a, b = cascade.computed_styles([test, match], browser)
    title, nodes, styles = _tree(test, a)
    other, target, css = _tree(match, b)
    if title != other:
        raise ValueError("different item headings")
    if name == SPACE:
        row = _spaces(nodes, styles, True) | dict(reference_case=_spaces(target, css, False))
    elif name == OUTLINE:
        row = _framed(test, nodes, styles, match, target, css)
    else:
        row = _fixed(nodes, styles) | dict(expected_rectangles=reference.rectangles(target, css))
    return row | dict(reference=ref)


def compare_spaces(row, data, references):
    target = row.get("reference_case")
    if (not target or len(references) != 1 or references[0][0] != "ok" or
            protocol.request(0, target) == protocol.request(0, row)):
        return dict(status="failed", error="missing independent whitespace reference")
    for doc, text in ((row, data), (target, references[0][1])):
        bounds, sep, ink = text.partition("|")
        if not sep or ink.strip():
            return dict(status="failed", error="unexpected nonzero paint or no native bounds")
        rects = [[0, 0, doc["context"]["width"], 0], [0, 0, doc["children"][0]["width"], 0]]
        checks = [dict(index=i, key=key, mode="equals", value=v) for i, rect in enumerate(rects)
                  for key, v in zip(("x", "y", "width", "height"), rect, strict=True)]
        try:
            actual = geometry.compare_bounds(dict(doc, checks=checks), bounds)
        except ValueError as error:
            return dict(status="failed", error=str(error))
        if actual["status"] != "passed" or any(actual["used_edges"]):
            return dict(status="failed", error="unexpected whitespace geometry", actual=actual)
    return dict(status="passed" if data == references[0][1] else "failed",
                comparison="identical zero-height boxes and empty paint", actual=data)
