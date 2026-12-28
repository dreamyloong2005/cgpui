"""Static, negative-stack-level underlays for opaque Grid paint fixtures."""

from . import ahem_reference, reference

BASE = {"position", "width", "height", "background-color"}
OPTIONAL = ahem_reference.METRICS


def check_block(node, style, parent, fields):
    required = BASE | fields
    if (node["parent"] != parent or node["tag"] != "div" or
            node["text"].strip(reference.SPACE) or style.get("display", "block") != "block" or
            style.get("position") != "absolute" or not required <= style.keys() or
            style.keys() - required - OPTIONAL):
        raise ValueError("unsupported negative-layer backdrop")
    if (not reference.color(style["background-color"]) or
            any(reference.length(style[key]) <= 0 for key in ("width", "height"))):
        raise ValueError("expected a visible fixed-size backdrop box")


def _slice(nodes, start, end, base):
    """Copy a single subtree and localize indices; never mutate cached DOMs."""
    out = []
    for i in range(start, end):
        parent = nodes[i]["parent"]
        if i == start:
            if parent != -1:
                raise ValueError("backdrop requires sibling roots")
        elif not start <= parent < i:
            raise ValueError("invalid backdrop subtree")
        else:
            parent += base - start
        out.append(dict(nodes[i], parent=parent))
    return out


def peel(nodes, styles, start, *, baseline_host=False):
    """Return the remaining Grid diagram plus its own authored background.

    Only a fixed, absolutely positioned block with all insets auto uses the
    same static position as the next in-flow block. With no margins or
    offsets, both origins are the caption-relative (0, 0). The reference
    painter may thus model the backdrop as a positioned local parent.
    """
    unchanged = nodes, styles, start, []
    if len(nodes) != len(styles) or not 0 <= start < len(nodes):
        raise ValueError("invalid backdrop input")
    style = styles[start]
    if (nodes[start]["parent"] != -1 or style.get("position") != "absolute" or
            style.get("z-index") != "-1"):
        return unchanged
    roots = [i for i in range(start + 1, len(nodes)) if nodes[i]["parent"] == -1]
    if len(roots) != 1 or styles[roots[0]].get("display") not in ("grid", "inline-grid"):
        return unchanged
    grid = roots[0]
    front = styles[grid]
    if (front["display"] == "inline-grid" and not baseline_host and front.get("vertical-align") != "top"
            and not ahem_reference.tall_first_line(nodes, styles, grid)):
        raise ValueError("unknown inline grid origin")
    if (front.get("position", "static") != "static" or "float" in front or
            any(key.startswith("margin-") for key in front) or
            any(str(s.get("z-index", "auto")).startswith("-") for s in styles[grid:])):
        raise ValueError("uncertain backdrop origin or stacking")

    check_block(nodes[start], style, -1, {"z-index"})
    width, height = (reference.length(style[k]) for k in ("width", "height"))
    layers = reference.frame(style, 0, 0, width, height, [0] * 4)
    i = start + 1
    while i < grid:
        node, s = nodes[i], styles[i]
        if node["text"].strip(reference.SPACE):
            ink, i = ahem_reference.underlay(nodes, styles, start, i, grid, width)
            layers.extend(ink)
        else:
            check_block(node, s, start, {"top", "left"})
            rect = [reference.length(s[k]) for k in ("left", "top", "width", "height")]
            layers.extend(reference.frame(s, *rect, [0] * 4))
            i += 1
    remaining = nodes[:start] + _slice(nodes, grid, len(nodes), start)
    return remaining, styles[:start] + styles[grid:], start, layers
