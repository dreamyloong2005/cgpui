"""One fixed block with an opaque background and a single native lanes tree."""
import re

from . import lanes_diagram, lanes_positioned_grid, reference


def _anonymous(nodes, styles, first):
    # Reify a single contiguous run at a grid boundary using inherited
    # font properties only. Never copy the parent's grid placement or fill.
    with_children = {node["parent"] for node in nodes}
    mapped, css, indices = [], [], {}
    for i, (node, style) in enumerate(zip(nodes, styles, strict=True)):
        parent = node["parent"]
        if parent != -1 and parent not in indices:
            raise ValueError("invalid lane frame parent")
        indices[i] = len(mapped)
        mapped.append(dict(node, parent=indices[parent] if parent != -1 else -1))
        css.append(style)
        if (i <= first or i in with_children or style.get("display") != "grid" or
                not node["text"].strip(reference.SPACE)):
            continue
        if (node.get("has_comment") or style.get("font-family", "").lower() != "ahem"
                or not re.fullmatch(r"[A-Za-z0-9 \t\n\r\f]+", node["text"])):
            raise ValueError("unsupported anonymous Grid paint text")
        mapped[-1]["text"] = ""
        mapped.append(dict(node, parent=indices[i], tag="div", attrs={}))
        css.append({k: v for k, v in style.items()
                    if k in {"font-family", "font-size", "line-height", "color", "writing-mode", "direction"}})
    return mapped, css


def request(nodes, styles, first, flush):
    frame = styles[first]
    if lanes_positioned_grid.matches(styles, first):
        return lanes_positioned_grid.request(nodes, styles, first, flush)
    parent, layers = None, []
    if (nodes[first]["tag"] == "div" and not nodes[first]["text"].strip(reference.SPACE)
            and frame.keys() == {"selected", "width", "height", "background-color"}
            and first+1 < len(nodes) and nodes[first+1]["parent"] == first
            and styles[first+1].get("display") in ("grid-lanes", "inline-grid-lanes")
            and all(n["parent"] > first for n in nodes[first+2:])):
        width, height = (reference.length(frame[k]) for k in ("width", "height"))
        if min(width, height) <= 0 or any(s.get("z-index", "0").startswith("-") for s in styles[first+1:]):
            raise ValueError("ambiguous lane frame")
        parent = frame
        layers = reference.frame(frame, 0, 0, width, height, [0] * 4)
        first += 1
    tree, css = _anonymous(nodes, styles, first)
    return lanes_diagram.request(tree, css, first, flush, parent), layers
