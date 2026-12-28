"""Non-native controls for the two justified rows with flexible spacers."""
from .position_style import px
from .reference_blocks import BODY_WIDTH


def groups(source):
    pending = False
    for group in source.roots:
        s = group["style"]
        if s == {"clear": "right"} and not group["children"] and pending:
            pending = False
            continue
        floated = s == {"float": "right", "clear": "right"}
        if pending and not floated:
            raise ValueError("unterminated group of right floats")
        pending = floated
        if s == {"text-align": "center"}:
            group, = group["children"]
            group = dict(group, style=dict(group["style"], **s))
        yield group
    if pending:
        raise ValueError("missing float clearance")


def _track(item):
    """Return size, color and positioning constraints without native geometry."""
    s = item["style"]
    if item["children"]:
        if set(s) != {"margin-left", "margin-right", "display"} or s["display"] != "block":
            raise ValueError("unsupported reference track wrapper")
        child, = item["children"]
        if child["style"].get("margin") != "auto":
            raise ValueError("expected a centered block track")
        s = {**child["style"], **s}
        item = child
    if item["children"]:
        raise ValueError("nested tracks")
    if "flex" in s:
        if s.keys() != {"display", "flex"} or s["flex"] not in ("0.5", "1"):
            raise ValueError("nonempty or unsupported spacer")
        return s, None, 0
    if s.keys() - {"width", "height", "background", "float", "display", "margin-left", "margin-right", "margin"}:
        raise ValueError("unsupported tile controls")
    return s, s["background"], px(s["width"])


def spacing(host, keys, margins):
    style = host["style"]
    if style.keys() - {"display", "direction", "width", "margin-bottom", "text-align", "float", "clear"}:
        raise ValueError("unsupported spacing reference")
    width = px(style.get("width", f"{BODY_WIDTH}px"))
    rtl = style.get("direction") == "rtl"
    tracks = [_track(item) for item in host["children"]]
    height, = {px(s["height"]) for s, color, _ in tracks if color is not None}
    free = width - sum(w for s, color, w in tracks)
    weights = sum(float(s["flex"]) for s, color, _ in tracks if color is None)
    if (free < 0 or bool(weights) != (style.get("display") == "flex")
            or margins["margin_bottom"] != px(style.get("margin-bottom", "0"))):
        raise ValueError("unsupported reference distribution")
    align = style.get("text-align", "right" if rtl or "float" in style else "left")
    if rtl:
        tracks.reverse()
    x = 0 if weights else {"left": 0, "center": free / 2, "right": free}[align]
    x += sum(w for s, _, w in tracks if s.get("float") == "left")
    tiles = {}
    for s, color, w in tracks:
        if color is None:
            x += free * float(s["flex"]) / weights
            continue
        if "float" in s:
            left = {"left": 0, "right": width - w}[s["float"]]
        elif "margin" in s:
            a, b = px(s["margin-left"]), px(s["margin-right"])
            left = a + (width - a - b - w) / 2
        else:
            left = x
            x += w
        if color in tiles:
            raise ValueError("ambiguous reference track")
        tiles[color] = [left, 0, w, height]
    if len(keys) != len(tiles) or any(border for _, border in keys):
        raise ValueError("different reference appearance")
    layers = [(rect.copy(), (fill, {})) for fill, rect in tiles.items()]
    return [[0, 0, width, height], *[tiles.pop(key) for key, _ in keys]], layers
