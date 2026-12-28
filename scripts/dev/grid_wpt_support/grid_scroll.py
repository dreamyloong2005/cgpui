"""Automatic and forced scrollbars paired with independent block references."""
import re

from . import boxes, diagram, glyph_paint, reference, scroll_columns, scroll_edges, scrolled_grid
from . import document_scroll, item_scroll, scroll_iframes, subgrid_scroll, window_scroll
from .parsing_cases import case
from .reftest_header import caption
from .scroll_paint import DX, DY, options

AUTO = re.compile(r"grid-model/grid-(?:areas-overflowing-grid-container-00[1-69]|overflow-padding-00[12])\.html")
COLUMNS = re.compile(r"grid-model/grid-container-scrollbar-(?:vertical-(?:lr|rl)-)?001\.html")
INLINE = "grid-model/grid-container-scrollbars-sizing-002.html"
BLOCK = {"selected", "width", "height", "background-color"}
OVERFLOW = {"overflow-x", "overflow-y"}


def document(grid, name, ref, browser):
    if name == item_scroll.ABSOLUTE:
        return [item_scroll.absolute(grid, name, ref, browser)]
    if name == document_scroll.NAME:
        return [document_scroll.pair(grid, name, ref, browser)]
    if name in scroll_iframes.NAMES:
        return scroll_iframes.collect(grid, name, ref, browser)
    if name in window_scroll.HASHES:
        return [window_scroll.pair(grid, name, ref, browser)]
    if name in (subgrid_scroll.STICKY, subgrid_scroll.PADDING):
        return [subgrid_scroll.pair(grid, name, ref, browser)]
    return None


def matches(name):
    return name in (item_scroll.FLEX, item_scroll.AHEM, INLINE, scrolled_grid.FLOAT,
                    scroll_edges.ABS, scroll_edges.SIGNED, *scrolled_grid.OFFSET) or bool(
        AUTO.fullmatch(name) or COLUMNS.fullmatch(name))


def _auto(nodes, styles, i, ref, css, j):
    if (len(nodes)-i not in (1, 2) or len(ref)-j != 2 or
            any(n["tag"] != "div" or n["text"].strip(reference.SPACE) or "image" in n for n in nodes[i:]+ref[j:]) or
            nodes[i]["parent"] != -1 or ref[j]["parent"] != -1 or ref[j+1]["parent"] != j):
        raise ValueError("invalid automatic overflow diagram")
    root, block, spacer = dict(styles[i]), css[j], css[j+1]
    if (any(s.get(k) != "auto" for k in OVERFLOW for s in (root, block)) or
            root.get("display") != "grid" or root.keys() - BLOCK - OVERFLOW -
            {"display", "box-sizing", "grid-template-rows", "grid-template-columns"} -
            {"padding-"+d for d in reference.SIDES} or block.keys() != BLOCK | OVERFLOW or
            spacer.keys() != {"width", "height", "selected"}):
        raise ValueError("expected auto overflow with one independent spacer")
    tree = [dict(nodes[i], parent=-1)]
    containing = None
    if len(nodes)-i == 2:
        child = styles[i+1]
        if (nodes[i+1]["parent"] != i or child.keys() - {"width", "height", "selected", "grid-column-start",
                "grid-row-start", "position", "left", "top"} - {"margin-"+k for k in reference.SIDES}):
            raise ValueError("unexpected overflow child")
        if "position" in child:
            # A static Grid does not establish the containing block.
            if child["position"] != "absolute" or not {"left", "top", "width", "height"} <= child.keys():
                raise ValueError("ambiguous external containing block")
            containing = {"viewport_cb": True}
        tree.append(dict(nodes[i+1], parent=0))
    opts = options(root)
    row = diagram.request(tree, [root, *styles[i+1:]], 0, containing)
    row["context"].update(opts)
    w, h = (reference.length(block[k]) for k in ("width", "height"))
    u, v = (reference.length(spacer[k]) for k in ("width", "height"))
    # Non-grid reference: a single empty child with fixed width/height.
    vertical = v > h or (u > w and v > h-DY)
    horizontal = u > w or (v > h and u > w-DX)
    cw, ch = w-DX*vertical, h-DY*horizontal
    frame = [w, h, 0, 0, cw, ch, max(cw, u), max(ch, v), horizontal, vertical, 0, 0, 0]
    row.update(expected_frame=frame, expected_rectangles=reference.frame(block, 0, 0, cw, ch, [0]*4))
    return row


def _float(nodes, styles, i, ref, css, j):
    for tree, group, k, display in ((nodes, styles, i, "grid"), (ref, css, j, None)):
        if (len(tree)-k != 2 or tree[k]["parent"] != -1 or tree[k+1]["parent"] != k or
                any(n["tag"] != "div" or "image" in n for n in tree[k:]) or
                tree[k]["text"].strip(reference.SPACE) or group[k].get("float") != "left" or
                group[k].get("display") != display or group[k].keys() - OVERFLOW - {"display", "selected", "float"} or
                any(group[k].get(key) != "scroll" for key in OVERFLOW) or group[k+1].keys() != BLOCK):
            raise ValueError("expected one shrink-to-fit text float")
    root = dict(styles[i])
    opts = options(root)
    del root["float"]
    row = diagram.request([dict(nodes[i], parent=-1), dict(nodes[i+1], parent=0)], [root, styles[i+1]], 0)
    row["context"].pop("width", None)
    row["context"].update(opts)
    label, style = ref[j+1], css[j+1]
    child = boxes.dimensions(style) | glyph_paint.label(label["text"], style)
    diagram.decorate(label, style, child, False)
    row.update(reference_case=case(label["line"], "reftest", property="grid-scroll-block",
                                    context=dict(bar_width=DX, bar_height=DY), children=[child]))
    return row


def _intrinsic(test, styles, ref, css):
    if len(test) != len(ref) or not test or len(test) % 2:
        raise ValueError("unpaired scroll frames")
    for i in range(0, len(test), 2):
        s, other = dict(styles[i]), css[i]
        inline = s.get("display") == "inline-grid"
        if (s.get("display") not in ("grid", "inline-grid") or
                other.get("display") != ("inline-block" if inline else None) or
                test[i].get("space_before") != ref[i].get("space_before")):
            raise ValueError("different inline scroll contexts")
        for tree, group in ((test, styles), (ref, css)):
            root, leaf = group[i:i+2]
            if (tree[i]["parent"] != -1 or tree[i+1]["parent"] != i or tree[i]["tag"] != "div" or
                    tree[i+1]["tag"] != "span" or root.keys() - OVERFLOW -
                    {"selected", "width", "background-color", "display"} or root.get("width") != "fit-content" or
                    root.get("overflow-x") != "scroll" or root.get("overflow-y") not in ("scroll", "hidden") or
                    leaf.keys() != BLOCK or any("image" in n or n["text"].strip(reference.SPACE) for n in tree[i:i+2])):
                raise ValueError("expected one fixed block on a scrolling intrinsic axis")
        opts = options(s)
        row = diagram.request([dict(test[i], parent=-1), dict(test[i+1], parent=0)], [s, styles[i+1]], 0)
        row["context"].update(opts, inline_probe=inline)
        leaf = css[i+1]
        w, h = (reference.length(leaf[k]) for k in ("width", "height"))
        vertical = other["overflow-y"] == "scroll"
        frame = [w+DX*vertical, h+DY, 0, 0, w, h, w, h, 1, vertical, h if inline else 0, 0, 0]
        paint = reference.frame(other, 0, 0, w, h, [0]*4) + reference.frame(leaf, 0, 0, w, h, [0]*4)
        row.update(expected_frame=frame, expected_rectangles=paint)
        yield row


def requests(nodes, styles, ref, css, name, path):
    if path in scrolled_grid.OFFSET:
        return scrolled_grid.offsets(nodes, styles, ref, css, name)
    a, i = caption(nodes, styles)
    b, j = caption(ref, css)
    if a != b:
        raise ValueError("different scroll captions")
    if path in (item_scroll.FLEX, item_scroll.AHEM):
        return [row | dict(reference=name) for row in item_scroll.requests(nodes, styles, i, ref, css, j, path)]
    if path == scroll_edges.ABS and not i and not j:
        rows = [scroll_edges.absolute(nodes, styles, ref, css)]
    elif path == scroll_edges.SIGNED and not i and not j:
        rows = scroll_edges.signed(nodes, styles, ref, css)
    elif path == INLINE and not i and not j:
        rows = list(_intrinsic(nodes, styles, ref, css))
    elif COLUMNS.fullmatch(path):
        rows = scroll_columns.requests(nodes, styles, i, ref, css, j)
    elif path == scrolled_grid.FLOAT:
        rows = [_float(nodes, styles, i, ref, css, j)]
    elif AUTO.fullmatch(path):
        rows = [_auto(nodes, styles, i, ref, css, j)]
    else:
        raise ValueError("unrecognized scrollbar fixture")
    for index, row in enumerate(rows):
        row.update(reference=name, panel_index=index, property="grid-scroll-port")
    return rows
