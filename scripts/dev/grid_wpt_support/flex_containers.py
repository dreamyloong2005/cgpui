"""Grids in a single-line flex container, with independent filled-square references."""
from . import boxes, cascade, diagram, glyph_paint, reference, viewport
from .parsing_cases import case
from .reftest_header import caption
from .reftest_sources import source

ORTHOGONAL = "grid-with-orthogonal-child-within-flexbox.html"
COLUMNS = tuple(f"grid-container-as-flex-item-00{i}.html" for i in (1, 2, 3))
NAMES = (*COLUMNS, ORTHOGONAL)


def _box(style):
    b = boxes.dimensions(style)
    ink = reference.color(style.get("background-color", "transparent"))
    diagram.put_color(b, "fill", ink)
    return b


def _column(nodes, css):
    if ([n["parent"] for n in nodes] != [-1, 2, 3, 4] or any(n["tag"] != "div" for n in nodes)
            or any(n["text"].strip(reference.SPACE) for n in nodes[:-1]) or nodes[-1]["text"] != "XX XX"):
        raise ValueError("unexpected column flex tree")
    outer, flex, grid, item = css
    if (outer != {"display": "grid"} or flex.keys() != {"display", "width", "flex-direction"} or
            flex["display"] != "flex" or flex["flex-direction"] != "column" or boxes.px(flex["width"]) <= 0 or
            grid.get("display") != "grid" or grid.get("width") != "100%" or
            "background-color" not in grid or grid.get("min-height", "0px") != "0px"):
        raise ValueError("unsupported Grid or column flex sizing")
    details = {k: v for k, v in grid.items() if k not in ("display", "width", "min-height", "background-color")}
    if details == {"flex-grow": "1", "flex-basis": "0%"}:
        sizing = dict(flex_grow=1, flex_shrink=1, basis_percent=0)
    elif (details.keys() == {"flex-shrink", "height"} and details["flex-shrink"] == "0"
          and boxes.px(details["height"]) > 0):
        sizing = dict(flex_grow=0, flex_shrink=0)
    else:
        raise ValueError("unsupported column basis")
    if (item.get("min-width") != "0px" or item.get("width") != "100%" or "background-color" not in item
            or item.get("color") != "rgba(0, 0, 0, 0)" or item.keys() - {
                "width", "min-width", "font-size", "font-family", "line-height", "color", "background-color",
                *("border-"+side+"-color" for side in reference.SIDES)}):
        raise ValueError("expected transparent wrapping Ahem text")
    label = _box(item) | boxes.text_run(nodes[-1]["text"], item)
    child = _box(grid) | sizing | dict(template=boxes.template(grid), children=[label])
    return case(nodes[0]["line"], "reftest", boxes.template(outer), "external-flex-column",
                context=boxes.root_box(outer, {}), children=[_box(flex), child])


def _orthogonal(nodes, css):
    if ([n["parent"] for n in nodes] != [-1, 1, 2, 3, 3, 1] or
            [n["tag"] for n in nodes] != ["div", "div", "div", "span", "span", "div"] or
            any(n["text"].strip(reference.SPACE) for n in nodes[:-1]) or nodes[-1]["text"] != "text"):
        raise ValueError("unexpected orthogonal flex tree")
    start, end = nodes[2]["offsets"]
    flex, grid, run, *rest = css
    mode = {"writing-mode": "vertical-rl", "line-height": "0px"}
    if (flex.keys() != {"display", "overflow-x", "overflow-y", "width"} or flex["display"] != "flex" or
            flex["overflow-x"] != "hidden" or flex["overflow-y"] != "hidden" or boxes.px(flex["width"]) <= 0 or
            grid.keys() != {"display", "height"} or grid["display"] != "grid" or boxes.px(grid["height"]) <= 0 or
            run != mode or not nodes[2]["text"][start:end] or rest[-1].keys() != {"background-color"}):
        raise ValueError("expected clipped flex row and vertical run")
    for s in rest[:2]:
        if (s.keys() != {*mode, "display", "width", "height", "background-color"} or
                not mode.items() <= s.items() or s["display"] != "inline-block" or
                min(boxes.px(s[k]) for k in ("width", "height")) <= 0):
            raise ValueError("expected two undecorated inline blocks")
    peer = glyph_paint.label(nodes[-1]["text"], rest[-1]) | _box(rest[-1])
    del peer["paint_label"]  # The native host rejects any visible part of this clipped sibling.
    child = _box(grid) | dict(template=boxes.template(grid), children=[
        dict(declarations=boxes.declarations(run, {"writing-mode"})), *map(_box, rest[:2])])
    return case(nodes[0]["line"], "reftest", "", "external-flex-orthogonal",
                context=boxes.dimensions(flex, True), children=[child, peer])


def pair(grid, name, ref, browser):
    test, other = (source(grid/path, grid) for path in (name, ref))
    a, b = cascade.computed_styles([test, other], browser)
    if test["images"] or other["images"] or any(viewport.origin(s, diagram=True) is not False for s in (a, b)):
        raise ValueError("unexpected flex document context")
    title, i = caption(test["nodes"], a)
    if (title, i) != caption(other["nodes"], b) or i != (1 if name == ORTHOGONAL else 2):
        raise ValueError("different flex captions")
    styles = [{k: v for k, v in s.items() if k != "selected"} for s in a[i:]]
    row = (_orthogonal if name == ORTHOGONAL else _column)(test["nodes"][i:], styles)
    return row | dict(reference=ref, expected_rectangles=reference.rectangles(other["nodes"], b))
