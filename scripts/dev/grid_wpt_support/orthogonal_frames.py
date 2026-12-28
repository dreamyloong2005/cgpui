"""A horizontal Grid box in a definite-width vertical containing block."""
from . import boxes, diagram, protocol, reference


def matches(nodes, styles, i):
    return (i+1 < len(nodes) and styles[i].get("writing-mode") in ("vertical-lr", "vertical-rl")
            and styles[i+1].get("display") == "grid" and "writing-mode" not in styles[i+1]
            and nodes[i+1]["parent"] == i)


def request(nodes, styles, i):
    if not matches(nodes, styles, i):
        raise ValueError("unpaired orthogonal containing block")
    parent, child = styles[i:i+2]
    if (nodes[i]["tag"] != "div" or nodes[i]["text"].strip(reference.SPACE)
            or parent.keys() - {"width", "writing-mode", "selected", "float"}
            or parent.get("float") not in (None, "left")
            or any(n["parent"] != i+1 for n in nodes[i+2:])
            or any(s.keys() & {"position", "direction", "writing-mode", "float"} for s in styles[i+1:])
            or child.keys() - boxes.GRID - {"selected", "min-width", "max-width", "background-color"}):
        raise ValueError("unsupported vertical containing block")
    width = reference.length(parent.get("width", "0px"))
    if not 0 < width <= 784:
        raise ValueError("expected a definite containing-block width")

    # CSS Writing Modes §7.3: the Grid's auto inline size is fit-content.
    # Its containing block has a definite physical width, even if that
    # block's own inline size (height) depends on this grid's contents.
    grid = dict(child, width="fit-content")
    for edge in ("min", "max"):
        if grid.get(edge+"-width") == "stretch":
            grid.pop(edge+"-width")
            grid[edge+"-inline-size"] = "stretch"
    css = [*styles[:i+1], grid, *styles[i+2:]]
    result = diagram.request(nodes, css, i+1, parent={"width": parent["width"]})
    result["context"]["available_width"] = width
    if parent["writing-mode"] == "vertical-rl":
        # Align to block-start only after the native Grid has its used size.
        result["context"]["vertical_parent_width"] = width
    return result


def pair(test, styles, start, ref, ref_styles, first, name):
    actual = request(test, styles, start)
    target = request(ref, ref_styles, first)
    if styles[start] != ref_styles[first] or protocol.request(0, actual) == protocol.request(0, target):
        raise ValueError("different orthogonal wrappers or identical requests")
    return dict(actual, reference_case=target, reference=name)
