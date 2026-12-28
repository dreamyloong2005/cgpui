"""Read only the verified uniform paint in solid-diagram image resources."""
from functools import lru_cache
import re
from urllib.parse import unquote
from xml.etree import ElementTree

from grid_wpt_support import png

_NS = "{http://www.w3.org/2000/svg}"


def positive(text):
    if not re.fullmatch(r"[1-9]\d{0,3}(?:px)?", text):
        raise ValueError("unrecognized SVG length")
    return int(text.removesuffix("px"))


def svg(url):
    raw = unquote(url.removeprefix("data:image/svg+xml,"))
    if len(raw) > 1024 or "!" in raw or "&" in raw or "?" in raw:
        raise ValueError("unsupported SVG resource")
    try:
        root = ElementTree.fromstring(raw)
    except ElementTree.ParseError as exc:
        raise ValueError("bad inline SVG") from exc
    if root.tag != _NS + "svg" or set(root.attrib) - {"width", "height", "viewBox"}:
        raise ValueError("unsupported SVG viewport")
    width, height = (positive(root.get(k)) if k in root.attrib else None for k in ("width", "height"))
    if "viewBox" in root.attrib:
        x, y, w, h = root.get("viewBox").split()
        w, h = positive(w), positive(h)
        if x != "0" or y != "0" or not (width or height):
            raise ValueError("viewBox-only or translated SVG")
        width, height = width or height*w/h, height or width*h/w
        if width*h != height*w:
            raise ValueError("nonuniform SVG viewBox")
    if not width or not height:
        raise ValueError("indefinite SVG dimensions")
    ink = None
    if len(root):
        rect, = root
        if (rect.tag != _NS + "rect" or len(rect) or set(rect.attrib) != {"width", "height", "fill"}
                or rect.get("fill") != "green" or rect.get("width") not in ("100%", str(width)) or
                rect.get("height") not in ("100%", str(height))):
            raise ValueError("not a solid SVG")
        ink = 0x008000
    return dict(image_width=width, image_height=height), ink


@lru_cache(maxsize=32)
def asset(path):
    source = path.read_bytes()
    # Ignore compressed author comments (never decoded); validate chunk CRCs
    # before passing the remaining payload to the strict shared PNG reader.
    if b"zTXt" in source:
        offset, parts = 8, [source[:8]]
        for tag, data in png._chunks(source):
            end = offset + len(data) + 12
            if tag != b"zTXt":
                parts.append(source[offset:end])
            offset = end
        source = b"".join([*parts, source[offset:]])
    result = png.describe(source)
    if "image_r" not in result:
        raise ValueError("nonuniform or transparent image")
    ink = sum(int(result["image_" + c]) << shift for c, shift in zip("rgb", (16, 8, 0)))
    return {k: result[k] for k in ("image_width", "image_height")}, ink
