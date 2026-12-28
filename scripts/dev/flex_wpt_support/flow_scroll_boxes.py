"""Map physical classic gutters and authored styles without importing controls."""
from .geometry_text import text_fields
from .position_style import dimensions, edges

# Match the native crash host's classic gutter. The remaining hosts use
# CGPUI's normal overlay policy, for which scrollbars reserve zero space.
CLASSIC = 15


def fields(node, *, root=False, gutter=0):
    style = dict(node["style"])
    extra = {}
    for k in tuple(style):
        if k.startswith("-webkit-") and style.get(k[8:]) == style[k]:
            del style[k]
    if style.get("height") == "auto":
        style.pop("height")
    if style.get("position") == "relative":
        style.pop("position")
        extra.update(relative_container=True, positioned=True)
    if (widths := style.pop("border-width", None)):
        for key, width in edges({"border": widths}, "border").items():
            style[key.replace("_", "-") + "-width"] = f"{width}px"
    if style.get("border", "").startswith("solid ") and len(style["border"].split()) == 3:
        _, width, color = style["border"].split()
        style["border"] = f"{width} solid {color}"
    for k in ("background", "background-color"):
        if style.get(k) == "lightgreen":
            del style[k]
    sizing = style.pop("box-sizing", None)
    display = style.get("display", "block")
    if display not in ("block", "flex", "inline-flex"):
        raise ValueError("unexpected scroll host display")
    if display != "block":
        extra.update(flex=True)
    overflow = style.pop("overflow", None)
    for axis, other in (("x", "y"), ("y", "x")):
        mode = style.pop("overflow-" + axis, overflow)
        if mode in ("auto", "scroll", "hidden"):
            extra["scrollable_" + axis] = True
            extra["clip_overflow"] = True
            if mode == "scroll" and gutter:
                extra["gutter_" + other] = gutter
        elif mode not in (None, "visible"):
            raise ValueError("unexpected scroll policy")
    if style.pop("scrollbar-color", None) not in (None, "red", "black white"):
        raise ValueError("unexpected scrollbar color")
    if style.pop("scrollbar-width", None) not in (None, "thin"):
        raise ValueError("unexpected scrollbar width")
    if style.pop("text-align", None) not in (None, "center"):
        raise ValueError("unexpected label alignment")
    style.pop("font-size", None)
    box, _ = dimensions(style, child=not root)
    if display != "block":
        box["style"] += ";display:" + display
    if sizing:
        box["style"] += ";box-sizing:" + sizing
    if "text" in node:
        extra.update(text_fields(dict(node, default_family="Times New Roman"), node["style"]))
    box.update(extra)
    return box


def native(node, gutter=0, *, root=True):
    box = fields(node, root=root, gutter=gutter)
    if node["children"]:
        box["children"] = [native(item, gutter, root=False) for item in node["children"]]
    return box


def metrics(box, index, widths=None, heights=None):
    checks = []
    for i, target in enumerate((widths, heights)):
        if target is None:
            checks.append(dict(target=0, axis=i, operation="client"))
        else:
            scroll, offset = target
            checks.append(dict(target=0, axis=i, operation="eq", value=scroll))
            checks.append(dict(target=0, axis=i, operation="offset", value=offset))
    return dict(kind="scroll", box=box, indices=[index], expected=checks)
