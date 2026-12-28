"""Subgrid reftests with anonymous items, intrinsic runs or sibling panels."""
import re

from . import backdrop, boxes, cascade, diagram, grid_panels, protocol, reference, viewport
from . import subgrid_baselines, subgrid_orthogonal
from .parsing_cases import case
from .reftest_header import caption

PATH = re.compile(r"alignment/grid-self-alignment-baseline-with-grid-00[1-4]\.html|"
                  r"subgrid/(?:auto-track-sizing-00[12]|orthogonal-writing-mode-00[1-5]|item-percentage-height-001|"
                  r"standalone-axis-size-00[56]|writing-directions-003|(?:subgrid-)?baseline-00[12])\.html")


def _body(doc, styles):
    # The body is the outer grid itself. Keep its declarations on a
    # native root, validating non-grid canvas properties as usual.
    html, body = styles[0]["wrapper"]
    root = {k: v for k, v in body.items() if k in boxes.GRID}
    styles[0]["wrapper"] = [html, {k: v for k, v in body.items() if k not in root}]
    if (root.get("display") != "grid" or viewport.origin(styles, diagram=True) is not True or
            any(n["tag"] != "div" for n in doc["nodes"])):
        raise ValueError("unexpected subgrid body")
    nodes = [dict(tag="body", text="", attrs={}, parent=-1, line=1)]
    nodes.extend(dict(n, parent=n["parent"]+1) for n in doc["nodes"])
    return diagram.request(nodes, [root, *styles], 0, flush=True)


def body_pair(grid, name, ref, browser):
    from .reftest_sources import fixture_input
    docs = [fixture_input(p, grid, False) for p in (name, ref)]
    styles = cascade.computed_styles(docs, browser)
    if styles[0][0]["wrapper"] != styles[1][0]["wrapper"]:
        raise ValueError("different grid body contexts")
    row, target = (_body(*pair) for pair in zip(docs, styles, strict=True))
    if protocol.request(0, row) == protocol.request(0, target):
        raise ValueError("indistinguishable body grids")
    return row | dict(reference=ref, reference_case=target)


def _panels(nodes, css):
    roots = [i for i, node in enumerate(nodes) if node["parent"] == -1]
    if not roots or roots[0] or len(roots) > 256:
        raise ValueError("unexpected subgrid panels")
    for start, end in zip(roots, roots[1:]+[len(nodes)], strict=True):
        yield backdrop._slice(nodes, start, end, 0), css[start:end]


def _article(tree, css, flush):
    # Text directly inside a grid creates an anonymous grid item. Give
    # that item the inherited text style, never the parent's placement.
    for i, (node, style) in enumerate(zip(tree, css, strict=True)):
        if (node["parent"] != i-1 or node["tag"] != ("div" if i else "article") or
                (style.get("display") != "grid" and (i or style.get("display") != "inline-grid")) or
                style.get("font-family") != "monospace" or "position" in style or
                style.keys() & {"direction", "writing-mode", "vertical-align"} or
                bool(node["text"].strip(reference.SPACE)) != (i == len(tree)-1)):
            raise ValueError("unexpected anonymous subgrid item context")
    leaf = dict(tree[-1], tag="span", attrs={}, parent=len(tree)-1)
    tree[-1] = dict(tree[-1], text="")
    inherit = {k: v for k, v in css[-1].items() if k in reference.TEXT and k != "display"}
    row = diagram.request([*tree, leaf], [*css, inherit], 0, flush=flush)
    row.update(property="grid-panel", label_panel=True, compare_baseline=True)
    return row


def _articles(nodes, styles, ref, css, name, flush):
    rows = []
    for (tree, used), (match, other) in zip(_panels(nodes, styles), _panels(ref, css), strict=True):
        if (tree[0].get("space_before") != match[0].get("space_before") or
                used[0].get("display") != other[0].get("display")):
            raise ValueError("different article flow")
        row, target = _article(tree, used, flush), _article(match, other, flush)
        if protocol.request(0, row) == protocol.request(0, target):
            raise ValueError("indistinguishable anonymous items")
        row.update(reference=name, reference_case=target, panel_index=len(rows))
        rows.append(row)
    return rows


def _run(nodes, styles, ref, css, name, flush):
    header, i = caption(nodes, styles)
    other, _ = caption(ref, css)
    start = i+3
    if (header != other or not 2 <= len(nodes)-start <= 64 or
            any(n["tag"] != "div" or n["text"].strip(reference.SPACE)
                for n in nodes[i:]) or
            [n["parent"] for n in nodes[i:start]] != [-1, i, i+1] or
            any(s.get("display") != "grid" for s in styles[i:i+2]) or
            styles[i+2] != {"selected": True, "font-size": "0px"} or
            any(s.keys() & {"direction", "writing-mode"} for s in styles[i:])):
        raise ValueError("unexpected inline run context")
    widths, heights = [], set()
    for node, style in zip(nodes[start:], styles[start:], strict=True):
        if (node["parent"] != start-1 or style.get("display") != "inline-block" or
                style.get("font-size") != "0px" or
                style.keys() != {"display", "font-size", "width", "height", "selected"}):
            raise ValueError("unsupported inline atom")
        widths.append(reference.length(style["width"]))
        heights.add(reference.length(style["height"]))
    if len(heights) != 1 or min(widths) <= 0 or min(heights) <= 0:
        raise ValueError("unsupported atom advances")
    row = diagram.request(nodes[:start], styles[:start], i, flush=flush)
    # Adjacent empty inline-blocks are unbreakable individually. Their
    # shared line has a zero-width separator and a zero-height font strut.
    leaf = row["children"][0]["children"][0]
    leaf.update(min_content=max(widths), max_content=sum(widths), space_width=0, line_height=heights.pop())
    leaf.update({f"word_{j}": width for j, width in enumerate(widths)})
    ink = reference.rectangles(ref, css, flush=flush)
    if not ink:
        raise ValueError("empty atom run reference")
    row.update(expected_rectangles=ink, reference=name)
    return row


def _stack(nodes, styles, flush):
    # Some absolutely-positioned descendants extend into the next
    # sibling's border. Retain the complete block stack for native paint.
    frames = []
    for tree, css in _panels(nodes, styles):
        if (css[0].get("display") != "grid" or "position" in css[0] or
                any(n["tag"] != "div" or n["text"].strip(reference.SPACE) for n in tree)):
            raise ValueError("unexpected positioned panel")
        row = diagram.request(tree, css, 0, flush=flush)
        frame = dict(row["context"], template=row["declarations"], children=row["children"])
        frames.append(frame)
    return case(nodes[0]["line"], "reftest", property="counter-frames", context={}, children=frames)


def _wrapped(nodes, styles):
    # A static decorated block with one auto-width, fixed-height grid
    # child. One 100% track preserves the full content width, including
    # when a child's intrinsic width would otherwise enlarge an auto track.
    padding = {"padding-"+side for side in reference.SIDES}
    if (len(nodes) < 3 or [n["parent"] for n in nodes] != [-1, 0]+[1]*(len(nodes)-2) or
            styles[0].keys()-reference.BORDER-padding-{"selected", "background-color"} or
            styles[1].get("display") != "grid" or reference.length(styles[1].get("height", "0px")) <= 0 or
            styles[1].keys()-boxes.GRID-{"height", "selected", "background-color"} or
            any(s.keys() & {"position", "writing-mode", "direction"} for s in styles)):
        raise ValueError("unexpected decorated reference block")
    css = [styles[0] | {"display": "grid", "grid-template-columns": "100%"}, styles[1]]
    for s in styles[2:]:
        if s.get("visibility") == "hidden":
            if s.keys() & reference.BORDER or s.get("display", "block") != "block":
                raise ValueError("unexpected hidden sizing leaf")
            s = {k: v for k, v in s.items() if k not in ("visibility", "background-color")}
        css.append(s)
    return css


def _context(wrapper):
    # An explicitly white backdrop equals the initial white comparison canvas.
    if not wrapper or len(wrapper) != 2:
        raise ValueError("missing subgrid context")
    return [{k: v for k, v in s.items() if (k, v) != ("background-color", "rgb(255, 255, 255)")}
            for s in wrapper]


def requests(doc, styles, target, css, name, flush, wrapper, other):
    nodes, ref = doc["nodes"], target["nodes"]
    if (not isinstance(flush, bool) or _context(wrapper) != _context(other) or
            any("image" in n for n in [*nodes, *ref])):
        raise ValueError("different subgrid wrappers or unsupported assets")
    if nodes[0]["tag"] == "article":
        return _articles(nodes, styles, ref, css, name, flush)
    if styles[0].get("text-decoration-line") == "underline" and flush:
        return subgrid_baselines.requests(doc, target, _panels(nodes, styles), _panels(ref, css), name)
    if nodes[0]["tag"] == "p":
        return [_run(nodes, styles, ref, css, name, flush)]
    if styles[0].get("display") == "inline-grid":
        return grid_panels._pair(nodes, styles, 0, ref, css, 0, name, flush)
    if any(n["text"].strip(reference.SPACE) for n in nodes):
        return subgrid_orthogonal.requests(_panels(nodes, styles), _panels(ref, css), name, flush)
    if "display" not in css[0]:
        css = _wrapped(ref, css)
    row, target = _stack(nodes, styles, flush), _stack(ref, css, flush)
    if (len(row["children"]) != len(target["children"]) or
            protocol.request(0, row) == protocol.request(0, target)):
        raise ValueError("missing independent block stack")
    row.update(reference=name, reference_case=target)
    return [row]
