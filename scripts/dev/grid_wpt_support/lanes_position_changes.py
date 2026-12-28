"""Reviewed positioned lane mutations and forced scrollbar hosts."""
from . import boxes, diagram, reference, scroll_paint
from .lanes_position import COLUMN, MUTATE, QUERY, ROW, SCROLL

BLOCK = {"width", "height", "selected", "background-color"}
FIELD = {"width", "height", "position", "selected", "background-color", *reference.SIDES} | boxes.ITEM


def _paint(style):
    if not BLOCK <= style.keys() or style.keys()-BLOCK-{"margin-bottom", "display"}:
        raise ValueError("expected a single colored reference rectangle")
    if style.get("display", "grid") != "grid":
        raise ValueError("unknown reference container")
    w, h = (boxes.px(style[k]) for k in ("width", "height"))
    return reference.frame(style, 0, 0, w, h, [0]*4)


def _append(row, node, style):
    if style.keys()-FIELD:
        raise ValueError("unexpected dynamic positioned layer")
    child = boxes.dimensions(style)
    diagram.decorate(node, style, child, False)
    row["children"].append(child)


def _dynamic(nodes, styles, k, ref, css, name, root_case):
    if (len(ref) != 1 or ref[0]["parent"] != -1 or "margin-bottom" in css[0]
            or [n["parent"] for n in nodes[k:]] != [-1, k, k, k]
            or styles[k+3].get("position") != "absolute"):
        raise ValueError("unexpected positioning mutation")
    row = root_case(nodes[k], styles[k])
    for n, s in zip(nodes[k+1:], styles[k+1:], strict=True):
        _append(row, n, s)
    if name == COLUMN:
        if nodes[k+1]["attrs"].get("id") != "target":
            raise ValueError("missing first height target")
        row.update(to="height")
        row["context"].update(next_height=50)
    elif name == ROW:
        if nodes[k+3]["attrs"].get("id") != "target":
            raise ValueError("missing absolute row target")
        row.update(to="grid-row:2/3")
    else:
        raise ValueError("unknown lane mutation")
    return [row | dict(property="lane-position-paint", expected_rectangles=_paint(css[0]), held_tile=0)]


def _container(nodes, styles, ref, css, name, root_case):
    if len(nodes) != 14 or len(ref) != 2 or any(n["parent"] != -1 for n in ref):
        raise ValueError("incomplete containing block query")
    rows = []
    for i, ident in enumerate(("cb-escape", "cb-capture")):
        k = i*7
        host, grid, item, query, owner, leaf, sibling = styles[k:k+7]
        if ([n["parent"] for n in nodes[k:k+7]] != [-1, k, k+1, k+2, k+3, k+4, k+1]
                or nodes[k+4]["attrs"].get("id") != ident
                or host.get("position") != "relative" or host.get("margin-bottom") != css[i].get("margin-bottom")
                or query != {"container-type": "size", "height": "100%", "selected": True}
                or owner.get("height") != "100%" or owner.get("position") != (None if i else "relative")
                or item.get("align-self") != "stretch" or leaf.get("position") != "absolute"):
            raise ValueError("invalid size query scope")
        row = root_case(nodes[k+1], grid, host)
        row["context"].update(query_min=100, capture=bool(i), outer_w=boxes.px(host["width"]),
                              outer_h=boxes.px(host["height"]))
        for j in (k+2, k+6, k+5):
            _append(row, nodes[j], styles[j])
        if name == MUTATE:
            row.update(to="query")
            row["context"].update(next_height=200, next_child_height=200)
        rows.append(row | dict(property="lane-position-paint", expected_rectangles=_paint(css[i]), held_tile=i))
    return rows


def _scroll(nodes, styles, ref, css, root_case):
    if (any([n["parent"] for n in tree] != [-1, 0] for tree in (nodes, ref))
            or any(css[0].get("overflow-"+d) != "scroll" for d in "xy")
            or css[0].keys()-reference.BORDER-{"width", "height", "position", "overflow-x", "overflow-y", "selected"}
            or styles[0] != css[0] | {"display": "grid-lanes", "grid-template-columns": "1fr"}
            or css[0].get("position") != "relative" or styles[1] != css[1] | {"grid-column-start": "1"}
            or css[1].keys() != {"selected", "background-color", "position", *reference.SIDES}
            or not reference.color(css[1]["background-color"])
            or not {"width", "height", *(f"border-{d}-width" for d in reference.SIDES)} <= css[0].keys()
            or css[1]["position"] != "absolute" or any(css[1][d] != "0px" for d in reference.SIDES)):
        raise ValueError("unsupported forced absolute scrollport")
    root = dict(styles[0])
    scroll_paint.options(root)
    w, h = (boxes.px(css[0][k]) for k in ("width", "height"))
    t, r, b, l = (boxes.px(css[0][f"border-{d}-width"]) for d in reference.SIDES)
    rows = []
    for dx, dy in ((scroll_paint.DX, scroll_paint.DY), (0, 0)):
        # Both bars are forced, not inferred from content. The gutters
        # are outside the lane padding box. Compare both host profiles.
        row = root_case(nodes[0], root)
        row["context"].update(bar_width=dx, bar_height=dy)
        _append(row, nodes[1], styles[1])
        rows.append(row | dict(expected_boxes=[[0, 0, w+l+r, h+t+b], [l, t, w-dx, h-dy]],
                               forced_gutters=[dx, dy]))
    return rows


def panels(nodes, styles, k, ref, css, first, name, root_case):
    if any(n["tag"] != "div" or n["text"].strip(reference.SPACE) for n in nodes[k:]+ref[first:]):
        raise ValueError("unexpected dynamic lane content")
    if name == SCROLL:
        return _scroll(nodes, styles, ref, css, root_case)
    if name in (QUERY, MUTATE):
        return _container(nodes, styles, ref, css, name, root_case)
    return _dynamic(nodes, styles, k, ref[first:], css[first:], name, root_case)
