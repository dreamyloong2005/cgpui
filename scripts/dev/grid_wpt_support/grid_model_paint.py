"""Inapplicable flow properties must still reach CGPUI's declaration parser."""
from . import ahem_reference, backdrop, boxes, diagram, reference

MULTICOL = {"column-width", "column-count"}
ITEM = {"float", "clear", "vertical-align"}


def matches(styles, start):
    root = start + 1
    return (root + 1 < len(styles) and styles[start].get("position") == "absolute"
            and styles[start].get("z-index") == "-1"
            and styles[root].get("display") in ("grid", "inline-grid")
            and bool(styles[root].keys() & MULTICOL or any(s.keys() & ITEM for s in styles[root+1:])))


def request(nodes, styles, start, flush):
    # A lone in-flow Grid after a caption. Its absolute sibling with no
    # authored insets is at the static block origin. Baseline adjustment
    # of the Grid relative to that background belongs to the native host.
    root = start + 1
    outer = styles[root]
    if (styles[start].keys() - backdrop.BASE - {"selected", "z-index"} or
            outer.keys() - ahem_reference.METRICS - MULTICOL - {"column-gap"} or
            nodes[root]["tag"] != "div" or nodes[root]["text"].strip(reference.SPACE) or
            any(s.keys() & {"font-family", "font-size", "line-height"} for s in styles[:start])):
        raise ValueError("unsupported formatting-context underlay or body strut")
    for node, style in zip(nodes[root+1:], styles[root+1:], strict=True):
        if (node["parent"] != root or node["tag"] not in {"div", "span"} or
                style.get("display", "block") != "block" or
                style.keys() - ahem_reference.METRICS - ITEM - {"width", "height", "background-color"}):
            raise ValueError("expected direct in-flow Grid items")
        if node["text"].strip(reference.SPACE) and style.get("font-family", "").lower() != "ahem":
            raise ValueError("expected Ahem or empty Grid items")
    inline = outer["display"] == "inline-grid"
    tree, css, index, layers = backdrop.peel(nodes, styles, start, baseline_host=inline)
    if index != start or not layers or len(tree) != len(nodes)-1:
        raise ValueError("missing static background")
    trimmed = [*css[:start], {k: v for k, v in outer.items() if k not in MULTICOL}]
    trimmed.extend({k: v for k, v in style.items() if k not in ITEM} for style in css[start+1:])
    row = diagram.request(tree, trimmed, start, flush=flush)
    for i, box in enumerate([row, *row["children"]]):
        extra = boxes.declarations(css[start+i], ITEM if i else MULTICOL)
        if extra:
            box["declarations"] = ";".join(filter(None, (box["declarations"], extra)))
    if inline:
        row["context"]["body_strut"] = True
    return row, layers
