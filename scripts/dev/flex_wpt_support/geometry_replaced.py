"""Checked image dimensions and allowed inert HTML form attributes."""
import re
from urllib.parse import unquote, urljoin

from .geometry_bitmap import png_dimensions

TAGS = {"input", "textarea", "button", "object", "embed", "select", "option", "label"}


def asset(fixture, href):
    base = "/css/css-flexbox/" + fixture.path.relative_to(fixture.grid).as_posix()
    return urljoin(base, href)


def replaced(fixture, tag, data, safe):
    for axis in ("width", "height"):
        if axis in data:
            if not re.fullmatch(r"\d{1,4}", data[axis]):
                raise ValueError("unsupported image dimension hint")
            safe[axis] = data[axis]
    if tag == "canvas":
        return dict(image_width=int(safe.get("width", 300)), image_height=int(safe.get("height", 150)))
    if data.get("onload") == "imageLoaded()" and not data.get("src"):
        if data.keys() - safe.keys() - {"onload", "alt"}:
            raise ValueError("unsupported pending image attributes")
        return dict(pending_image=True)
    if data.keys() - safe.keys() - {"src", "alt"}:
        raise ValueError("unsupported image attributes")
    url = asset(fixture, data.get("src", ""))
    if unquote(url) == 'data:image/svg+xml,<svg xmlns="http://www.w3.org/2000/svg" />':
        return dict(svg_no_ratio=True, image_width=300, image_height=150)
    svg = re.fullmatch(r"data:image/svg\+xml,<svg viewBox='0 0 1 1' width='(\d{1,4})' "
                       r"height='(\d{1,4})' xmlns='http://www.w3.org/2000/svg' ></svg>", unquote(url))
    if svg:
        return dict(image_width=int(svg[1]), image_height=int(svg[2]))
    if not re.fullmatch(r"/css/css-flexbox/support/[\w-]+\.png", url):
        raise ValueError("unsupported image source")
    return png_dimensions(fixture.grid / "support" / url.rsplit("/", 1)[1])


def attributes(fixture, tag, data):
    node = fixture.nodes[-1]
    attrs = node["attrs"]
    if tag == "object":
        node["image"] = replaced(fixture, "img", {"src": data["data"]}, attrs)
    if tag == "embed":
        if data.get("type") != "application/x-webkit-test-webplugin" or "src" in data:
            raise ValueError("unsupported embedded source")
        node["image"] = dict(image_width=300, image_height=150, svg_no_ratio=True)
        fixture.stack.pop()  # embed is void; do not change the shared Grid parser.
    if tag == "input":
        kind = data.get("type", "text")
        if kind not in ("text", "range", "button", "reset", "submit", "checkbox", "radio"):
            raise ValueError("unsupported input type: " + str(kind))
        attrs["type"] = kind
    if tag in ("input", "textarea"):
        if data.keys() - attrs.keys() - {"size", "cols", "rows", "value"}:
            raise ValueError("unsupported form attributes")
        for key in ("size", "cols", "rows", "value"):
            if key in data:
                attrs[key] = data[key]
