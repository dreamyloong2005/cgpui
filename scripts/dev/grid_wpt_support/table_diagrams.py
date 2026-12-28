"""Undecorated CSS tables with at most one anonymous cell in native Grid probes."""
import re

from . import boxes


def empty_item(layout, n):
    """An empty CSS table has no anonymous rows or cells to measure.

    Keep its aspect ratio, percentage and alignment on the Grid item.
    Only the native Grid knows the definite size of the assigned area.
    """
    node, style = layout.nodes[n], layout.styles[n]
    parent = layout.styles[node["parent"]]
    if (node["tag"] != "div" or layout.children[n] or node["text"].strip()
            or parent.get("display") != "inline-grid" or len(layout.children[node["parent"]]) != 1
            or not all(re.fullmatch(r"[1-9]\d*px", parent.get(k, "")) for k in ("width", "height"))
            or style.get("box-sizing") != "border-box" or style.get("height") != "100%"
            or not re.fullmatch(r"[1-9]\d* / [1-9]\d*", style.get("aspect-ratio", ""))
            or style.keys() - {"box-sizing", "height", "aspect-ratio", "display", "writing-mode",
                               "justify-self", "background-color", "selected"}):
        raise ValueError("unsupported empty CSS table item")
    return dict(fixed_table=True, template="", children=[])


def fixed_item(layout, n, indices):
    """One fixed empty block wrapped by CSS table fixup (no HTML cell UA rules)."""
    node, style = layout.nodes[n], layout.styles[n]
    if (len(layout.children[n]) != 1 or node["tag"] != "div" or node["text"].strip()
            or style.get("display") != "table"
            or style.keys() - {"selected", "display", "background-color"}
            or layout.styles[node["parent"]].keys() - {
                "display", "selected", "width", "height", "grid-template-columns", "grid-template-rows"}):
        raise ValueError("unsupported anonymous table item")
    child, = layout.children[n]
    leaf, content = layout.nodes[child], layout.styles[child]
    if (leaf["tag"] != "div" or layout.children[child] or leaf["text"].strip()
            or content.keys() - {"width", "height", "selected"}
            or not all(boxes.px(content.get(k, "0px")) > 0 for k in ("width", "height"))):
        raise ValueError("expected one fixed empty block in an anonymous cell")
    indices.extend((n, child))
    return dict(template="", fixed_table=True, children=[boxes.dimensions(content)])


def cell_grid(nodes, styles, start):
    """No border, spacing or other cells: only the Grid's intrinsic width matters."""
    cell = nodes[start]
    if (cell["tag"] != "div" or cell["parent"] != -1 or cell["text"].strip()
            or styles[start].keys() - {"display", "selected"} or len(nodes) != start + 3):
        raise ValueError("unsupported table-cell paint host")
    grid, image = nodes[start+1:]
    template, item = styles[start+1:]
    if (grid["tag"] != "div" or grid["parent"] != start or grid["text"].strip()
            or template.get("display") != "grid"
            or template.keys() - {"display", "selected", "grid-template-columns", "grid-template-rows"}
            or not all(re.fullmatch(r"[1-9]\d*px", template.get("grid-template-" + axis, ""))
                       for axis in ("columns", "rows"))
            or image["tag"] != "img" or image["parent"] != start + 1 or "image" not in image
            or item.get("height") != "100%" or any(item.get("overflow-" + k, "clip") != "clip" for k in "xy")
            or item.keys() - {"selected", "height", "overflow-x", "overflow-y"}):
        raise ValueError("expected an image inside one fixed grid track in a table-cell")
    return start + 1
