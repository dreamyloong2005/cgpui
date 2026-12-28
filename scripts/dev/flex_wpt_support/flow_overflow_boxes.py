"""CSS inputs and independent CSSOM assertions, including signed scroll ranges."""
from .flow_scroll_boxes import fields, metrics
from .position_style import px, SIDES
from .reference_alignment_source import run


def border(css):
    parts = css.get("border", "0 solid transparent").split()
    if len(parts) == 2:
        if parts[0] == "solid":
            parts.insert(0, "3px")  # CSS medium
        else:
            parts.append("black")
    width, kind, color = parts
    if kind != "solid":
        raise ValueError("unknown border style")
    return px(width), css.get("border-color", color)


def native(node, font=None, root=True):
    css = dict(node["style"])
    extra = {}
    b, _ = border(css)
    css.pop("border-color", None)
    css.pop("border", None)
    if b:
        css["border"] = f"{b}px solid black"
    css.pop("background", None)
    if css.get("position") == "relative":
        extra.update({"relative_" + k: px(css.pop(k)) for k in SIDES if k in css})
    if css.get("overflow") == "clip":
        css.pop("overflow")
        extra.update(clip_overflow=True, scrollable_x=False, scrollable_y=False)
    if css.get("overflow-y") == "auto":
        css.setdefault("overflow-x", "auto")
    if "text" in node:
        if not font:
            raise ValueError("unmodeled text")
        extra.update(run(node, *font))
    box = fields(dict(style=css), root=root)
    if node["children"]:
        box["children"] = [native(item, font, False) for item in node["children"]]
    return dict(box, **extra)


def ranges(box, size, edge, scroll, reverse):
    result = metrics(box, 0, *[(s, c + 2 * edge) for s, c in zip(scroll, size, strict=True)])
    result["signed"] = True
    for i, (client, extent, rev) in enumerate(zip(size, scroll, reverse, strict=True)):
        for op, value in (("size", client), ("min", client - extent if rev else 0),
                          ("max", 0 if rev else extent - client)):
            result["expected"].append(dict(target=0, axis=i, operation=op, value=value))
    return result


def panels(rows):
    boxes, expected, checks = zip(*rows, strict=True)
    return [dict(kind="flows", comparison="scroll-fixed-controls", boxes=list(boxes), expected=list(expected)), *checks]
