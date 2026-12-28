"""Proof by identical presentation and independently derived border boxes."""
from .position_controls import control
from .position_panels import native
from .position_style import edges


def _rows(source):
    for root in source.roots:
        if root["style"] == {"font-size": "0"}:
            if not root["children"]:
                raise ValueError("empty alignment strip")
            yield root["children"]
        else:
            yield [root]


def _panels(source):
    boxes, signature = [], []
    for row in _rows(source):
        strip = []
        for node in row:
            box, appearance = native(node)
            s = node["style"]
            if "width" not in box or "height" not in box or not all(
                    {"width", "height"} <= child.keys() for child in box["children"]):
                raise ValueError("indefinite size in alignment control")
            if any(not info["borders"] and info["fill"] is None for info in appearance["colors"]):
                raise ValueError("unpainted comparison subject")
            strip.append(dict(appearance, margins=edges(s, "margin"),
                              host={k: s[k] for k in ("float", "clear", "position", "display",
                                                     "vertical-align") if k in s}))
            boxes.append(box)
        signature.append(strip)
    return boxes, signature


def equivalent_sources(source, reference):
    # A shared dotted border is not approximated by a solid stroke: compare
    # *all* of the shapes, with their actual border styles and stacking order.
    tested, signatures = _panels(source)
    controls, reference_signatures = _panels(reference)
    if signatures != reference_signatures or not tested or tested == controls:
        raise ValueError("different appearance or identical native alignment inputs")
    colors = [panel["colors"] for group in reference_signatures for panel in group]
    return dict(boxes=tested, expected=[control(panel) for panel in controls], signature=signatures, position_controls=colors,
                comparison="fixed-control-border-boxes")
