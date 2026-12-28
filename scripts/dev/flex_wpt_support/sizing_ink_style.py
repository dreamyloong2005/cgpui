"""Read each document's paints in DOM order without transporting any reference dimensions."""
from .panel_colors import color
from .position_style import px


def _brush(value):
    if value == "#ddd":
        return 0xdddddd
    if value == "silver":
        return 0xc0c0c0
    return color(value)


def _items(root, font, em):
    css = root["style"]
    if root.get("tag") not in ("table", "tr"):
        spec = css.get("border", "0 solid").split()
        if len(spec) not in (2, 3) or spec[1] != "solid" or css.get("border-radius") not in (None, "50%"):
            raise ValueError("unsupported sizing edge")
        width = px(spec[0])
        item = dict(fill=_brush(css.get("background")), edge=color(spec[2] if len(spec) == 3 else "black")
                    if width else -1, widths=[width]*4, radius=50 if "border-radius" in css else 0,
                    style={k: v for k, v in css.items() if k in ("padding", "writing-mode", "overflow")})
        if root.get("text"):
            item["text"] = root["text"]
            if "font" in css or font:
                size, family = css.get("font", font).split()
                size, line = size.split("/")
                item["style"]["line-height"] = line
                if family == "Ahem" and size == line:
                    item["ahem"] = px(size)
                elif family != "monospace":
                    raise ValueError("unsupported sizing font")
            elif css.get("font-family") == "Ahem":
                item["ahem"] = em
        yield item
    for child in root["children"]:
        yield from _items(child, font, em)


def describe(roots, *, font=None, em=None):
    return [list(_items(root, font, em)) for root in roots]
