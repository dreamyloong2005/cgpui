"""Paint metadata from each document's own CSS and resource definitions."""
from hashlib import sha256
from .flow_figure_assets import resource
from .geometry_bitmap import png_dimensions
from .panel_colors import color
from .position_style import px


def _brush(css):
    fill = css.get("background", css.get("background-color"))
    result = dict(fill=color(fill) if fill else None, edge=None)
    if css.get("border", "0") != "0":
        length, style, ink = css["border"].split()
        if style not in ("dotted", "solid") or not px(length) > 0:
            raise ValueError("unsupported replaced border")
        result["edge"] = [px(length), style, color(ink)]
    return result


def _asset(folder, node):
    paint = _brush(node["style"])
    src = node.get("asset", node.get("src"))
    if src in ("canvas", "video", "iframe"):
        # No poster, media, canvas content or child document. A transparent
        # surface still requires an ImagePaint command and correct bounds.
        paint["resource"] = dict(source=src, size=[300, 150], rgb=None)
    elif src not in ("textarea", "fieldset"):
        if src != "support/solidblue.png":
            raise ValueError("unexpected PNG")
        path = folder / src
        paint["resource"] = resource(path, "/css/css-flexbox/" + src, png_dimensions(path))
    return paint


def basic(folder, host):
    items = [_brush(host["style"])]
    children = host["children"]
    text = host.get("text")
    if "text" in children[0]:
        text = children[0]["text"]
        children = children[1:]
    if text:
        vertical = host["style"].get("float") == "left"
        items.append(dict(_brush({}), label=text, em=8 if vertical else None,
                          line_height=None if vertical else px(host["style"]["line-height"])))
    items.extend(_asset(folder, child) for child in children)
    return dict(items=items)


def image(folder, root, img):
    return dict(items=[_brush(root["style"] if root else {}), _asset(folder, img)])


def minimum_item(item):
    s = item["style"]
    child, = item["children"]
    mode = s.get("overflow-x", s.get("overflow-y", "visible"))
    return dict(items=[_brush({}), _brush(s), _brush(child["style"])], clip=mode != "visible")


def descriptor(doc, src, size, rgb):
    data = src.encode() if src.startswith("data:") else (doc.base / "css/css-flexbox" / src).read_bytes()
    return dict(source="inline-svg" if src.startswith("data:") else src, rgb=rgb,
                size=[size["image_width"], size["image_height"]], sha256=sha256(data).hexdigest())


def minimum(root, branch, image, asset, backdrop, target):
    items = [_brush(root["style"])]
    if branch is not image:
        items.append(_brush(branch["style"]))
    items.append(dict(_brush(image["style"]), resource=asset))
    source = dict(items=items)
    if backdrop:
        s = backdrop["style"]
        source["under"] = [0, 0, px(s["width"]), px(s["height"]), color(s["background-color"])]
    css = target["style"]
    paint = _brush(css)
    edge = paint["edge"][0] if paint["edge"] else 0
    rect = [0, 0, px(css["width"]) + 2*edge, px(css["height"]) + 2*edge]
    return source, dict(items=[paint], fixed=[rect])
