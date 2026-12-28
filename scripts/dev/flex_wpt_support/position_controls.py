"""Independent controls: fixed corner anchors or equal tracks with no flexing."""
from .position_source import declarations
from .position_style import SIDES


def _dimensions(box):
    if any(box.get("padding_" + side, 0) or side in box for side in SIDES):
        raise ValueError("unexpected inset in alignment control")
    w = box["width"] + box.get("border_left", 0) + box.get("border_right", 0)
    h = box["height"] + box.get("border_top", 0) + box.get("border_bottom", 0)
    return w, h


def _offset(slack, keyword, reverse):
    if keyword not in ("flex-start", "flex-end", "start", "end"):
        raise ValueError("not a corner anchor")
    return slack if keyword.endswith("end") != reverse else 0


def _corner(box, item, style):
    css = dict(declarations(item["style"]))
    if (css.keys() - {"align-self"} or style.keys() - {"display", "flex-direction", "flex-flow",
            "flex-wrap", "writing-mode", "align-content", "align-items", "justify-content"}):
        raise ValueError("unsupported single-item control")
    direction = style.get("flex-direction", "row")
    wrap = style.get("flex-wrap", "nowrap")
    if "flex-flow" in style:
        direction, wrap = style["flex-flow"].split()
    if direction not in ("row", "column", "row-reverse", "column-reverse") or wrap not in (
            "nowrap", "wrap", "wrap-reverse"):
        raise ValueError("unsupported control axes")
    if style.get("writing-mode", "horizontal-tb") not in ("horizontal-tb", "vertical-rl"):
        raise ValueError("unsupported control writing mode")
    vertical = style.get("writing-mode") == "vertical-rl"
    horizontal = direction.startswith("row") != vertical
    along = style.get("justify-content", "flex-start")
    across = [s[k] for s, k in [(style, "align-content"), (style, "align-items"), (css, "align-self")] if k in s]
    if len(across) > 1 or ("align-content" in style and (wrap == "nowrap" or item.get("absolute"))):
        raise ValueError("ambiguous cross-axis anchor")
    across = across[0] if across else "flex-start"
    x, y = (along, across) if horizontal else (across, along)
    reverse_x = direction.endswith("-reverse") if horizontal else wrap == "wrap-reverse"
    reverse_y = wrap == "wrap-reverse" if horizontal else direction.endswith("-reverse")
    w, h = _dimensions(item)
    dx = box["width"] - w - item["margin_left"] - item["margin_right"]
    dy = box["height"] - h - item["margin_top"] - item["margin_bottom"]
    if not item.get("absolute") and min(dx, dy) < 0:
        raise ValueError("control item requires shrinkage")
    left = item["margin_left"] + _offset(dx, x, vertical != (reverse_x and x.startswith("flex-")))
    top = item["margin_top"] + _offset(dy, y, reverse_y and y.startswith("flex-"))
    yield left, top, w, h


def _tracks(box, children, style):
    if any(item.get("absolute") or any(item["margin_" + s] for s in SIDES) for item in children):
        raise ValueError("unexpected positioned track item")
    sizes = [_dimensions(item) for item in children]
    rules = [dict(declarations(item["style"])) for item in children]
    plain = {"flex-shrink": "0"}
    if style == {"flex-flow": "row nowrap", "align-content": "flex-end", "justify-content": "start",
                 "align-items": "center"}:
        x = 0
        for (w, h), css in zip(sizes, rules, strict=True):
            if css not in (plain, dict(plain, **{"align-self": "start"})):
                raise ValueError("unexpected item in fixed row")
            yield x, 0 if "align-self" in css else (box["height"] - h) / 2, w, h
            x += w
    elif style == {"flex-flow": "column wrap", "align-content": "start", "justify-content": "center",
                   "align-items": "center"} and len(set(sizes)) == 1 and all(css == plain for css in rules):
        w, h = sizes[0]
        count = box["height"] // h
        if not count or len(sizes) % count:
            raise ValueError("incomplete control column")
        for i in range(len(sizes)):
            col, row = divmod(i, count)
            yield col * w, row * h + (box["height"] - count * h) / 2, w, h
    else:
        raise ValueError("unsupported alignment control strip")


def control(box):
    style = dict(declarations(box["style"]))
    items = box["children"]
    frames = _corner(box, items[0], style) if len(items) == 1 else _tracks(box, items, style)
    return [[0, 0, *_dimensions(box)], *[[box.get("border_left", 0) + x,
                                           box.get("border_top", 0) + y, w, h] for x, y, w, h in frames]]
