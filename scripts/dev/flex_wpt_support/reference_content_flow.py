"""Independent content dimensions for intrinsic controls with no shrinking."""
from .position_style import px


def _edge(css):
    return px(css["border"].split()[0]) + px(css.get("padding", "0"))


def _same(node, ref):
    if any(node.get(k) != ref.get(k) for k in ("text", "bitmap", "tag", "children")):
        raise ValueError("unmatched intrinsic inputs")
    if any(node["style"].get(k) != ref["style"].get(k) for k in ("background", "border", "padding", "font")):
        raise ValueError("unmatched intrinsic paint")


def _natural(node, main, cross, span):
    css = node["style"]
    if node.get("bitmap"):
        image = node["bitmap"]
        # CSS Flexbox 9.2: the control has a definite single line with
        # default stretch. Transfer its content cross size through the ratio.
        distance = px(css[cross]) if cross in css else span - 2 * _edge(css)
        return distance * image["image_" + main] / image["image_" + cross]
    if node["children"]:
        block, = node["children"]
        if block["style"]["display"] != "block":
            raise ValueError("not a fixed generated block")
        return px(block["style"][main])
    if "text" not in node:
        return 0
    em = px(css["font"].split()[0])
    if main == "width":
        return len(node["text"]) * em
    available = px(css[cross]) if cross in css else span - 2 * _edge(css)
    count, advance = 1, 0
    for word in node["text"].split():
        w = len(word) * em
        if advance and advance + em + w > available:
            count, advance = count + 1, 0
        advance += (em if advance else 0) + w
    return em * count


def spaced(source, target):
    css = target["style"]
    if source["style"] != css or css["justify-content"] != "space-between":
        raise ValueError("unknown fixed content row")
    row = css["flex-direction"] == "row"
    main, cross = ("width", "height") if row else ("height", "width")
    edge, w, h = _edge(css), px(css["width"]), px(css["height"])
    sizes = []
    for node, ref in zip(source["children"], target["children"], strict=True):
        _same(node, ref)
        style = ref["style"]
        if main in style or style["flex-shrink"] != "0" or style["min-" + main] != "0":
            raise ValueError("nonintrinsic reference item")
        inner = _edge(style)
        size = _natural(ref, main, cross, px(css[cross])) + 2 * inner
        breadth = px(style[cross]) + 2 * inner if cross in style else px(css[cross])
        sizes.append((size, breadth, inner, ref["children"]))
    gap = (px(css[main]) - sum(item[0] for item in sizes)) / (len(sizes) - 1)
    if gap < 0:
        raise ValueError("unmodeled negative gap")
    frames = [[0, 0, w + 2 * edge, h + 2 * edge]]
    cursor = edge
    for size, breadth, inner, children in sizes:
        x, y, width, height = (cursor, edge, size, breadth) if row else (edge, cursor, breadth, size)
        frames.append([x, y, width, height])
        for child in children:
            style = child["style"]
            frames.append([x + inner, y + inner, px(style["width"]), px(style["height"])])
        cursor += size + gap
    return frames


def floated(source, target, available):
    item, = source["children"]
    ref, = target["children"]
    _same(item, ref)
    css = ref["style"]
    if target["style"]["clear"] != "both" or css["float"] != "left":
        raise ValueError("not an independent float control")
    edge = _edge(css)
    vertical = css.get("flex-direction") == "column"
    width = height = 0
    frames = []
    if ref.get("bitmap"):
        width, height = ref["bitmap"]["image_width"], ref["bitmap"]["image_height"]
    for child in ref["children"]:
        style = child["style"]
        if child["children"] or child.get("text") or style.get("flex") not in (None, "none"):
            raise ValueError("flexible or nested control leaf")
        border = _edge(style)
        bitmap = child.get("bitmap")
        w, h = (bitmap["image_" + k] if bitmap else px(style[k]) for k in ("width", "height"))
        w, h = w + 2 * border, h + 2 * border
        frames.append([edge if vertical else edge + width, edge + height if vertical else edge, w, h])
        width, height = (max(width, w), height + h) if vertical else (width + w, max(height, h))
    outer = source["style"]
    w, h = width + 2 * edge, height + 2 * edge
    host = [0, 0, px(outer["width"]) if "width" in outer else available,
            px(outer["height"]) if "height" in outer else h]
    return [host, [0, 0, w, h], *frames]
