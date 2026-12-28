"""Inert block content for paint fixtures, independent of any reference.

Layout.item already measured in-flow children with descendants.content.
Only account for a leaf if we can also preserve all its visible paint.
"""
from . import boxes, inline_image, reference
from .fixtures import INERT_TAGS


def _positioned(layout, n, child, box):
    """Let native Grid resolve both the containing block and static position."""
    grid = layout.styles[layout.nodes[n]["parent"]]
    host = layout.styles[n]
    leaf = layout.styles[child]
    if (grid.get("position") not in ("relative", "absolute") or
            any("direction" in s or "writing-mode" in s for s in (grid, host, leaf)) or
            "position" in host or "max_content" in box or
            leaf.get("display", "block") != "block" or
            leaf.keys() & {"content", "::before", "::after", "align-self", "justify-self"}):
        raise ValueError("unsupported block positioning host")
    box.update(block_anchor=True, children=[boxes.dimensions(leaf)])


def _in_flow(host, leaf, box):
    # A single empty block contributes its outer size. A transparent
    # inline-block still contributes a line and a baseline via descendants.
    if ("max_content" not in box or
            leaf.keys() - reference.TEXT - {"width", "height", "background-color"} or
            leaf.get("display", "block") not in ("block", "inline-block") or
            any(boxes.px(leaf[k]) < 0 for k in ("width", "height") if k in leaf)):
        raise ValueError("unmeasured block paint descendant")
    ink = reference.color(leaf.get("background-color", "transparent"))
    if ink is None:
        return
    # For a fixed undecorated block the intrinsic measurements are also
    # its paint size. The host's final content origin comes from CGPUI.
    if (leaf.get("display", "block") != "block" or
            host.keys() & {"direction", "writing-mode", "overflow-x", "overflow-y"} or
            not {"width", "height"} <= leaf.keys() or
            box["max_content"] != boxes.px(leaf["width"]) or
            box["line_height"] != boxes.px(leaf["height"])):
        raise ValueError("unsupported block paint dimensions")
    box.update(zip(("block_r", "block_g", "block_b"), ink, strict=True))


def attach(layout, n, box, indices):
    children = layout.children[n]
    host = layout.styles[n]
    if (len(children) != 1 or host.get("display", "block") != "block" or
            layout.nodes[n]["text"].strip(reference.SPACE)):
        raise ValueError("non-grid paint descendant")
    child, = children
    node, leaf = layout.nodes[child], layout.styles[child]
    if inline_image.inert_canvas(n, layout.nodes, layout.styles, layout.children):
        indices.append(child)  # Already measured, with no bitmap ink or decorations.
        return
    if (layout.children[child] or "image" in node or node["tag"] not in INERT_TAGS | {"div", "span"} or
            node["text"].strip(reference.SPACE)):
        raise ValueError("nonempty or replaced block paint descendant")
    if leaf.get("position") == "absolute":
        _positioned(layout, n, child, box)
    else:
        _in_flow(host, leaf, box)
    indices.append(child)
