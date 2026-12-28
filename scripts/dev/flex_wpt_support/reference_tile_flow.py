"""Fixed reference tiles: complete rows and offset block stacks."""
from .position_style import PALETTE, px

LABEL = {"color": "white", "line-height": "40px", "text-align": "center", "vertical-align": "middle"}
PAINT = {"background", "background-color", "border", *LABEL}


def signature(node):
    """Identify source boxes by authored presentation, never by DOM index."""
    s = node["style"]
    if node["children"] or s.keys() >= {"background", "background-color"}:
        raise ValueError("non-atomic tile")
    rgb = PALETTE[s.get("background", s.get("background-color"))]
    text = {k: v for k, v in s.items() if k in LABEL}
    if text and text != LABEL:
        raise ValueError("unexpected text formatting")
    return node.get("label"), rgb, s.get("border"), tuple(sorted(text.items()))


def decoration(style):
    fill = style.get("background", style.get("background-color", "transparent"))
    return PALETTE[fill], style.get("border")


def _measure(s):
    edge = 0
    if "border" in s:
        length, kind, color = s["border"].split()
        if kind != "solid" or color not in PALETTE:
            raise ValueError("unmodeled tile border")
        edge = px(length)
    return px(s["width"]) + 2 * edge, px(s["height"]) + 2 * edge, edge


def _packed(host):
    """The control must fill its area exactly, with no flexing or leftover space."""
    s = host["style"]
    row_wrap = s.get("display") == "flex" and s.get("flex-flow") == "row wrap"
    allowed = {"width", "height", "background", "margin-bottom", "direction", "writing-mode", "border"}
    if row_wrap:
        allowed.update(("display", "flex-flow"))
    if (s.keys() - allowed
            or s.get("direction", "ltr") != "ltr" or s.get("writing-mode", "horizontal-tb") != "horizontal-tb"):
        raise ValueError("non-horizontal control")
    width, height, edge = _measure(s)
    x = y = edge
    h = mode = None
    for i, item in enumerate(host["children"]):
        t = item["style"]
        if t.keys() - {"width", "height", "display", "float"} - PAINT:
            raise ValueError("unsupported tile placement")
        flow = t.get("float"), t.get("display")
        if row_wrap:
            if flow != (None, None) or item.get("label"):
                raise ValueError("expected empty fixed-size tiles")
        elif (mode and flow != mode) or (flow != ("left", None) and
                (flow != (None, "inline-block") or (i and item["separator"]))):
            raise ValueError("expected adjacent reference tiles")
        mode = flow
        w, next_h, _ = _measure(t)
        if h and h != next_h:
            raise ValueError("uneven reference rows")
        h = next_h
        if x + w > width - edge or min(w, h) < 1:
            raise ValueError("incomplete tile row")
        yield item, [x, y, w, h]
        x += w
        if x == width - edge:
            x = edge
            y += h
    if x != edge or y != height - edge:
        raise ValueError("incomplete reference tiling")


def _stack(items):
    y = x = 0
    floating = items[0]["style"].get("float") == "left"
    for node in items:
        s = node["style"]
        offsets = {"float"} if floating else s.keys() & {"margin-top", "margin-left"}
        if (s.keys() != {"width", "height", "background-color"} | offsets or
                floating and s.get("float") != "left"):
            raise ValueError("unexpected top-level tile")
        w, h, _ = _measure(s)
        if not floating:
            x = px(s.get("margin-left", "0"))
            y += px(s.get("margin-top", "0"))
        if x + w > 784 or min(w, h) < 1:
            raise ValueError("unexpected top-level tile sizing")
        yield node, [x, y, w, h]
        if floating:
            x += w
        else:
            y += h


def expected(roots, host, identities):
    packed = bool(roots[0]["children"])
    if packed:
        control, = roots
        for key in ("border", "margin-bottom"):
            if host["style"].get(key) != control["style"].get(key):
                raise ValueError("different host border or spacing")
    coords = {}
    for item, frame in (_packed(roots[0]) if packed else _stack(roots)):
        key = signature(item)
        if key in coords:
            raise ValueError("ambiguous reference tiles")
        coords[key] = frame
    if len(set(identities)) != len(identities) or set(identities) != coords.keys():
        raise ValueError("reference tiles do not match the test")
    width, height = (max(r[i] + r[i + 2] for r in coords.values()) for i in (0, 1))
    if packed:
        width, height, _ = _measure(roots[0]["style"])
    outer = [0, 0, width, height]
    # Preserve the reference's own paint and stacking order. Reorder only
    # the rectangles used to compare exact per-item layout in source order.
    panel = dict(host=decoration(roots[0]["style"] if packed else {}), outer=outer,
                 items=list(coords.items()))
    return [outer, *[coords[key] for key in identities]], panel
