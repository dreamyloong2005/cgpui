"""Thirteen independent inline content-alignment frames in each writing mode."""
import re

from . import boxes, glyph_paint, reference
from .parsing_cases import case
from .reftest_header import DiagramFixture, stylesheet

PATH = re.compile(r"grid-lanes/alignment/grid-lanes-(?:align|justify)-content-00[1-4]\.html")
FONT = {"font-family": "monospace", "font-size": "15px", "line-height": "15px", "selected": True}
PADDING = {"padding-"+s for s in reference.SIDES}
STYLE = FONT.keys() | reference.BORDER | PADDING | {"color", "background-color", "writing-mode"}
PLACE = {"grid-"+axis+"-"+side for axis in ("row", "column") for side in ("start", "end")}
FRAME = STYLE | {"grid-template-columns", "grid-template-rows", "display", "width", "height",
                 "align-items", "justify-items", "row-gap", "column-gap", "margin-right", "vertical-align",
                 "background-clip", "justify-content", "align-content"}


def source(path, grid):
    f = DiagramFixture(path, grid)
    if (f.stack or f.executable or f.special or f.loose_text or any(f.document_attrs.values()) or
            any(n["tag"] not in ("grid", "item", "div") for n in f.nodes)):
        raise ValueError("unexpected content alignment gallery")
    css = stylesheet(f.css)
    if "1ch" in css:
        # CSSOM serializes 1ch as the browser font's zero advance. Only
        # recover the authored unit when a *single* grid rule owns it.
        override = re.compile(r"\b(all|grid(?:-template(?:-columns)?)?)\s*:", re.I)
        if (override.findall(css) != ["grid-template-columns"] or
                not re.search(r"\bgrid\s*\{[^{}]*grid-template-columns:\s*1ch auto;", css) or
                any(override.search(n["attrs"].get("style", "")) for n in f.nodes if n["parent"] == -1)):
            raise ValueError("ambiguous native ch rule")
        for node in f.nodes:
            if node["parent"] == -1:
                node["native_columns"] = "1ch auto"
    if "column-count" in css:
        if (not re.search(r"\.column-item\s*\{[^{}]*break-inside:\s*avoid;", css) or
                css.count("break-") != 1 or any("break-" in n["attrs"].get("style", "") for n in f.nodes)):
            raise ValueError("unexpected multicolumn break rule")
        for n in f.nodes:
            if "column-item" in n["attrs"].get("class", "").split():
                n["avoid"] = True
    return dict(nodes=f.nodes, css=css, check_wrapper=True, selector="*", images={})


def _columns(ref, css, i):
    """Lower balanced, indivisible line boxes to an independent fixed Grid.

    Only handle the case where the tallest item already gives a feasible
    column height. The row lines are distances between fragment edges,
    not an approximation of the positions in the lanes under test.
    """
    root, container = ref[i:i+2]
    frame, multi = css[i:i+2]
    count = int(multi["column-count"])
    width = boxes.px(multi["column-width"])
    gap = boxes.px(multi["column-gap"])
    if (frame.get("display") != "inline-block" or frame.get("position") != "relative" or
            not 1 <= count <= 6 or width <= 0 or gap < 0 or
            boxes.px(frame["width"]) != (width+gap)*count-gap or
            container["tag"] != "div" or container["parent"] != i or container["text"].strip() or
            multi.get("height") != "max-content" or not FONT.items() <= multi.items() or
            multi.keys()-FONT.keys()-{"height", "column-gap", "column-width", "column-count", "color"}
            -{"border-"+s+"-color" for s in reference.SIDES}):
        raise ValueError("unexpected balanced column frame")
    entries = []
    for j in range(i+2, i+8):
        item = dict(css[j])
        height = boxes.px(item.pop("height"))
        margin = boxes.px(item.pop("margin-bottom"))
        if (ref[j]["parent"] != i+1 or ref[j]["tag"] != "div" or not ref[j].get("avoid") or
                item.pop("width") != multi["column-width"] or margin < 0 or height != boxes.px(item["line-height"]) or
                item.keys()-FONT.keys()-{"color", "background-color", "padding-top"}
                -{"border-"+s+"-color" for s in reference.SIDES}):
            raise ValueError("unexpected column fragment")
        entries.append((ref[j], item, height+boxes.px(item.get("padding-top", "0px")), margin))
    limit = max(h for _, _, h, _ in entries)
    col, y = 1, 0
    edges = {0, limit}
    fragments = []
    for node, item, height, margin in entries:
        if y+height > limit:
            col, y = col+1, 0
        edges.update([y, y+height])
        fragments.append((node, item, col, y, y+height))
        y += height+margin
    if col > count:
        raise ValueError("tallest column item does not balance the fragments")
    edges = sorted(edges)
    lines = [f"{b-a:g}px" for a, b in zip(edges, edges[1:])]
    grid = dict(frame)
    del grid["position"]
    grid.update({"display": "inline-grid", "column-gap": multi["column-gap"],
                 "grid-template-columns": f"repeat({count}, {width:g}px)", "grid-template-rows": " ".join(lines)})
    nodes, styles = [root], [grid]
    # Fragment rectangles are disjoint. Match them by the original digit
    # after independent column-major packing, not by reference DOM order.
    for node, item, col, start, end in sorted(fragments, key=lambda f: f[0]["text"]):
        nodes.append(node | dict(tag="item", parent=0))
        styles.append(item | {"grid-column-start": str(col), "grid-row-start": str(edges.index(start)+1),
                              "grid-row-end": str(edges.index(end)+1)})
    return _panel(nodes, styles, 0, False)


def _panel(nodes, styles, i, lane):
    frame = dict(styles[i])
    if (nodes[i]["tag"] != "grid" or nodes[i]["parent"] != -1 or nodes[i]["text"].strip() or
            frame.keys()-FRAME or frame.get("display") != ("inline-grid-lanes" if lane else "inline-grid") or
            not FONT.items() <= frame.items()):
        raise ValueError("unexpected inline content frame")
    state = {k: v for k, v in frame.items() if k in STYLE | {"margin-right", "background-clip"}}
    frame.pop("margin-right", None)
    if frame.pop("vertical-align", None) not in (None, "text-top"):
        raise ValueError("unexpected inline content alignment")
    context = boxes.root_box(frame, {"width": "800px"})
    if lane:
        context.update(grid_profile=1, native_lane_frame=True)
    for side in reference.SIDES:
        context["border_"+side] = boxes.px(frame["border-"+side+"-width"])
    if nodes[i].get("native_columns"):
        if lane or not frame["grid-template-columns"].endswith("px auto"):
            raise ValueError("unmatched ch track")
        frame["grid-template-columns"] = nodes[i]["native_columns"]
        context["lane_native_ch"] = True
    children = []
    labels = []
    for j in range(i+1, i+7):
        leaf, item = nodes[j], styles[j]
        if (leaf["tag"] != "item" or leaf["parent"] != i or leaf["text"] != str(j-i) or
                not FONT.items() <= item.items() or item.keys()-STYLE-PLACE or
                item.get("writing-mode") != frame.get("writing-mode") or "background-color" not in item):
            raise ValueError("unexpected inline alignment digit")
        labels.append({k: v for k, v in item.items() if k not in PLACE})
        child = boxes.dimensions(item)
        child.update(glyph_paint.label(leaf["text"], FONT))
        if "writing-mode" in frame:
            child.update(vertical=True, vertical_rl=frame["writing-mode"] == "vertical-rl")
        children.append(child)
    row = case(nodes[i]["line"], "reftest", boxes.template(frame), context=context, children=children,
               property="lane-position" if lane else "lane-position-grid")
    return row, (state, labels)


def requests(nodes, styles, ref, css, name, flush):
    multicol = css[0].get("display") == "inline-block"
    if flush is not True or len(nodes) != 91 or len(ref) != (104 if multicol else 91):
        raise ValueError("unexpected inline panel count")
    rows = []
    for i in range(0, len(nodes), 7):
        row, state = _panel(nodes, styles, i, True)
        target, other = _columns(ref, css, len(rows)*8) if multicol else _panel(ref, css, i, False)
        if state != other:
            raise ValueError("unequal digit ink or frame decorations")
        if "writing-mode" not in styles[i]:
            row["context"]["inline_baseline"] = target["context"]["inline_baseline"] = True
            if multicol or css[i].get("vertical-align") == "text-top":
                target["context"]["top_line"] = True
        rows.append(row | dict(reference=name, reference_case=target, panel_index=len(rows), nonempty_labels=True))
    return rows
