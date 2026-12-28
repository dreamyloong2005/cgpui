"""Outer positioned block, static flex child and one absolutely positioned grandchild."""
from .position_panels import native
from .position_style import dimensions, edges


def _panel(node):
    outer = node["style"]
    if outer.keys() != {"position", "border", "width", "margin"} or outer["position"] != "relative":
        raise ValueError("expected a positioned outer block with auto height")
    flex, = node["children"]
    item, = flex["children"]
    css = flex["style"]
    if css.keys() - {"display", "width", "height", "border", "vertical-align", "margin-left",
                     "flex-direction", "writing-mode"}:
        raise ValueError("unsupported flex static-position rectangle")
    child = dict(item["style"])
    if child.keys() - {"position", "border", "background", "opacity", "width", "height", "margin",
                       "align-self", "top", "left"} or child["position"] != "absolute":
        raise ValueError("unexpected outer-CB positioned subject")
    opacity = float(child.pop("opacity"))
    if not 0 < opacity <= 1:
        raise ValueError("invisible absolute child")
    panel, layer = native(dict(flex, children=[dict(item, style=child)]))
    panel.update(flex=True, **edges(css, "margin"))
    # The identical outer margins separate panels, and are outside the relative block.
    block, paint = dimensions(outer)
    block.update(block_host=True, flow_root=True, positioned=True, relative_container=True, children=[panel])
    signature = [outer, css, paint, layer, opacity, edges(child, "margin")]
    return block, signature, child


def _frames(block, css):
    """Non-safe reference: fixed insets use the outer padding box; auto uses the flex anchor."""
    panel, = block["children"]
    item, = panel["children"]
    if css["align-self"] != "center":
        raise ValueError("expected plain center on the reference")
    col = "flex-direction:column" in panel["style"]
    vertical = "writing-mode:vertical-rl" in panel["style"]
    outer, origin, size, child, dims = [], [], [], [], []
    for i, (axis, before, after) in enumerate((("width", "left", "right"), ("height", "top", "bottom"))):
        start = block["border_" + before]
        pos = start + panel["margin_" + before]
        inner = pos + panel["border_" + before]
        span = panel[axis] + panel["border_" + before] + panel["border_" + after]
        length = item[axis] + item["border_" + before] + item["border_" + after]
        slack = panel[axis] - length - item["margin_" + before] - item["margin_" + after]
        cross = (col != vertical) == (i == 0)
        offset = slack / 2 if cross else slack if vertical and not i else 0
        edge = start + item[before] if before in item else inner + offset
        origin.append(pos)
        size.append(span)
        child.append(edge + item["margin_" + before])
        dims.append(length)
        outer.append(start + block.get(axis, span) + block["border_" + after])
    return [[0, 0, *outer], [*origin, *size], [*child, *dims]]


def outer_panels(test, reference):
    boxes, expected, signatures, colors = [], [], [], []
    for node, control in zip(test.roots, reference.roots, strict=True):
        box, signature, css = _panel(node)
        target, appearance, props = _panel(control)
        if signature != appearance or set(css) & {"left", "top"} or css["align-self"] != "safe center":
            raise ValueError("mismatched layers in outer containing block")
        boxes.append(box)
        signatures.append(signature)
        _, _, frame, flex, opacity, _ = appearance
        parent, item = flex["colors"]
        colors.append([frame, parent, dict(item, opacity=opacity)])
        expected.append(_frames(target, props))
    return dict(boxes=boxes, expected=expected, signature=signatures, position_controls=colors,
                comparison="outer-cb-border-boxes")
