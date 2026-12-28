"""Fixed divs used by the static track sizing testharness fixtures."""
import re

from .parsing_fixtures import dimensions, properties


def grid_style(style, placement=False):
    def is_grid(name):
        return name == "grid" or name.startswith("grid-") or name in {
            "display", "gap", "row-gap", "column-gap", "align-content", "justify-content"}
    def item(name):
        return name.startswith(("grid-column", "grid-row", "grid-area")) and not name.endswith("-gap")
    return ";".join(f"{k}:{v}" for k, v in style.items() if is_grid(k) and item(k) == placement)


def _px(text):
    match = re.fullmatch(r"(\d+(?:\.\d+)?)px|0", text)
    if not match:
        raise ValueError(f"unsupported CSS box length: {text}")
    return float(match[1] or 0)


def _box(style):
    box = dimensions(style)
    if "zoom" in style:
        raise ValueError("CSS zoom is not applied by native Grid layout")
    for size in ("width", "height", "min-width", "min-height", "max-width", "max-height"):
        if size in style and style[size] not in ("auto", "none"):
            box[size.replace("-", "_")] = _px(style[size])
    border = _px(style.get("border", "0").split()[0])
    for side in ("top", "right", "bottom", "left"):
        for edge in ("padding", "margin"):
            value = _px(style.get(f"{edge}-{side}", style.get(edge, "0")))
            if edge == "padding":
                value += border
            if value:
                box[f"{edge}_{side}"] = value
    # Style's min/max apply to the outer box; these fixtures use content-box.
    for axis, sides in (("height", ("top", "bottom")), ("width", ("left", "right"))):
        inset = sum(box.get(f"{edge}_{side}", 0) for edge in ("padding", "margin") for side in sides)
        for name in ("min_" + axis, "max_" + axis):
            if name in box:
                box[name] += inset
    if style.get("overflow") == "hidden":
        box["hidden"] = True
    return box


def _style(fixture, node, parent, index, scope):
    style = fixture.style(node)
    keys = ["." + name for name in parent.attrs.get("class", "").split()]
    keys.append("#" + parent.attrs.get("id", ""))
    for prefix in keys:
        for child in ("div", f":nth-child({index})"):
            style.update(fixture.rules.get(prefix + " > " + child, {}))
    for name in node.attrs.get("class", "").split():
        style.update(fixture.rules.get(f"#{scope} .{name}", {}))
    style.update(properties(node.attrs.get("style", "")))
    return style


def _children(fixture, root, scope):
    result = []
    for index, node in enumerate(root.children, 1):
        style = _style(fixture, node, root, index, scope)
        child = dict(declarations=grid_style(style, True), **_box(style))
        if node.text.strip():
            raise ValueError("nonempty text requires browser font metrics")
        if style.get("display") in ("grid", "inline-grid"):
            child.update(template=grid_style(style), children=_children(fixture, node, scope))
        elif node.children:
            # A single empty, fixed-size block contributes its dimensions
            # intrinsically without specifying a preferred size on the item.
            block, = node.children
            fixed = fixture.style(block)
            if block.children or block.text.strip() or fixed.keys() - {"width", "height"}:
                raise ValueError("unsupported nested block")
            width = _px(fixed.get("width", "0"))
            child.update(max_content=width, min_content=width,
                         line_height=_px(fixed.get("height", "0")))
        result.append(child)
    return result


def boxes(fixture, name, extra, uniform_zoom=None):
    root = fixture.ids[name]
    style = fixture.style(root) | extra
    if style.get("display") not in ("grid", "inline-grid"):
        raise ValueError("expected a grid container")
    children = _children(fixture, root, name)
    if uniform_zoom is not None:
        style.pop("zoom")
        if any("template" in child or child["declarations"] for child in children):
            raise ValueError("expected simple, unpositioned blocks under uniform zoom")
    context = _box(style)
    if uniform_zoom is not None:
        context["uniform_zoom"] = uniform_zoom
    return dict(declarations=grid_style(style), context=context, children=children)
