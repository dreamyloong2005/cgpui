"""Small independent reference formatting contexts for native label comparisons."""
import re

from . import boxes, reference


def _fixed(style, axis):
    return bool(re.fullmatch(r"\d+(?:\.\d+)?px", style.get(axis, "")))


def _atomic(nodes, styles, root):
    if nodes[root]["text"].strip(reference.SPACE) or root + 1 == len(nodes):
        return False
    for n, s in zip(nodes[root+1:], styles[root+1:], strict=True):
        if (n["parent"] != root or n["tag"] != "div" or "image" in n or
                s.get("display", "block") != "block" or not n["text"].strip(reference.SPACE)):
            return False
    return True


def normalize(nodes, styles, root, flush):
    """Only the reference is lowered. Never consult the other tree's labels or sizes."""
    parent = styles[root]
    if (not parent.keys() - {"selected"} and not nodes[root]["text"].strip(reference.SPACE)
            and nodes[root]["tag"] == "div" and len(nodes) > root+1
            and nodes[root+1]["parent"] == root and styles[root+1].get("display") == "flex"
            and _atomic(nodes, styles, root+1)):
        child = normalize(nodes, styles, root+1, flush)
        if child[root+1].get("display") == "grid":
            return [*styles[:root], {"display": "grid"}, *child[root+1:]]
    if (nodes[root]["tag"] != "div" or parent.get("display", "block") not in ("flex", "block")
            or not _atomic(nodes, styles, root)):
        return styles
    fields = {"selected", "display", "background-color", "width", "height"}
    if parent.get("position") == "relative":
        # Every child is out of flow and has an explicit containing
        # block and both physical starts. No static positions are needed.
        if (parent.keys() - fields - {"position"} or not all(_fixed(parent, k) for k in boxes.SIDES)
                or any(s.keys() - fields - {"position", "left", "top", "z-index"}
                       or s.get("position") != "absolute"
                       or not all(_fixed(s, k) for k in ("left", "top", "width", "height"))
                       for s in styles[root+1:])):
            return styles
        grid = dict(parent, display="grid")
    elif parent.get("display") == "flex":
        if parent.keys() - fields - {"flex-direction"}:
            return styles
        column = parent.get("flex-direction") == "column"
        if not column and "flex-direction" in parent:
            return styles
        main, other = ("height", "width") if column else ("width", "height")
        if (other in parent and not _fixed(parent, other) or
                any(s.keys() - fields or not _fixed(s, main) or other in s for s in styles[root+1:])):
            return styles
        # Reject possible shrink rather than simulating it with a Grid.
        tracks = [s[main] for s in styles[root+1:]]
        if main in parent or not column:
            available = boxes.px(parent.get(main, "800px" if flush else "784px"))
            if sum(map(boxes.px, tracks)) > available:
                return styles
        grid = dict(parent, display="grid")
        grid.pop("flex-direction", None)
        grid["grid-template-" + ("rows" if column else "columns")] = " ".join(tracks)
        grid["align-content" if column else "justify-content"] = "start"
    else:
        # A single unadorned block fills the available inline size;
        # a fixed width overrides that stretch. No margin collapse.
        if (len(nodes) != root+2 or parent.keys() - {"selected", "background-color"} or
                styles[-1].keys() - fields or not _fixed(styles[-1], "width")):
            return styles
        grid = dict(parent, display="grid")
    return [*styles[:root], grid, *styles[root+1:]]
