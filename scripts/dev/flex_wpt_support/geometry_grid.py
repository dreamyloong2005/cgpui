"""Nested CSS Grid subjects. Layout and baseline export stay in CGPUI."""
COMMON = {"direction", "writing-mode", "text-orientation"}
GRID = COMMON | {"column-gap", "row-gap", "align-content", "align-items", "justify-content",
                 "justify-items", "grid-template-columns", "grid-template-rows", "grid-auto-flow",
                 "grid-auto-columns", "grid-auto-rows", "flex-grow", "flex-shrink", "flex-basis",
                 "align-self", "order", "box-sizing"}
ITEM = COMMON | {"align-self", "justify-self", "order"}


def grid_inputs(box, css, style, parent, root):
    if style.get("display") == "grid":
        if parent.get("display", "block") not in ("flex", "inline-flex", "block"):
            raise ValueError("unsupported grid host")
        box["grid"] = True
        css.append("display:grid")
        return GRID
    if not root and parent.get("display") == "grid":
        if style.get("display") in ("flex", "inline-flex") and parent.get("native-grid-root"):
            box["grid_item"] = True
            return None
        if style.get("display", "block") != "block" or "position" in style and not parent.get("native-grid-root"):
            raise ValueError("expected a block grid item")
        box["grid_item"] = True
        return ITEM
    return None
