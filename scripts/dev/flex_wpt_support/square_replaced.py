"""Restricted SVG viewport paint and verified transparent indexed PNGs."""
import base64
import re
import struct

from grid_wpt_support import png
from .square_images import asset, svg


def close_canvas(doc):
    parent, node = (doc.nodes[i] for i in doc.stack[-2:])
    if (parent["tag"] == "div" and node["tag"] == "canvas" and "image" in node
            and not node.get("offsets") and not node["text"].strip()):
        doc.handle_endtag("canvas")


def image(fixture, url, data, safe):
    if url.startswith("data:image/svg+xml,"):
        size, ink = svg(url)
    elif url.startswith("data:image/png;base64,"):
        size, ink = transparent(url)
    elif re.fullmatch(r"/css/support/[\w-]+\.svg", url):
        size, ink = resource(fixture.grid.parents[1] / url[1:])
    elif re.fullmatch(r"/css/(?:css-flexbox/)?support/[\w-]+\.png", url):
        size, ink = asset(fixture.grid.parents[1] / url[1:])
    else:
        raise ValueError("external bitmap")
    for axis in ("width", "height"):
        if axis in data:
            if not data[axis].isdigit():
                raise ValueError("nonintegral image hint")
            safe[axis] = data[axis]
    fixture.images[len(fixture.nodes)-1] = ink
    return size


def transparent(url):
    # A one-entry palette with zero alpha cannot produce opaque ink.
    data = base64.b64decode(url.removeprefix("data:image/png;base64,").strip(), validate=True)
    parts = png._chunks(data)
    _, header = next(parts)
    if len(header) != 13:
        raise ValueError("invalid PNG header")
    w, h, depth, kind, compression, filters, interlace = struct.unpack(">IIBBBBB", header)
    if (not 0 < min(w, h) <= max(w, h) <= 2048 or
            (depth, kind, compression, filters, interlace) != (1, 3, 0, 0, 0)):
        raise ValueError("not a one-bit indexed PNG")
    stream, palette, alpha = png._parts(parts, kind, depth)
    if len(palette) != 3 or alpha != b"\0":
        raise ValueError("not a transparent palette")
    stride = (w + 7) // 8
    raw = png._inflate(stream, (stride+1)*h)
    previous = bytearray(stride)
    for i in range(0, len(raw), stride+1):
        row = bytearray(raw[i+1:i+1+stride])
        png._unfilter(raw[i], row, previous, 1)
        if any(row[:-1]) or row[-1] >> (-w % 8):
            raise ValueError("invalid palette index")
        previous = row
    return dict(image_width=w, image_height=h), None


def rect(fixture, attrs):
    root = fixture.nodes[fixture.stack[-1]]
    image = root["image"]
    attr = dict(attrs)
    if (not image.get("svg_ratio_only") or root.get("svg_rect") or len(attr) != len(attrs) or
            attr.keys() != {"fill", "width", "height"} or attr["fill"] not in {"red", "green"}):
        raise ValueError("expected one flat SVG rectangle")
    if not all(attr[k] in ("100%", str(image["image_" + k])) for k in ("width", "height")):
        raise ValueError("partial SVG rectangle")
    root["svg_rect"] = True
    fixture.images[fixture.stack[-1]] = 0x008000 if attr["fill"] == "green" else 0xff0000


def resource(path):
    # This pinned support resource is an SVG with a viewBox and no natural
    # size. Parse its single full-viewport rectangle, never fetch a DTD.
    match = re.fullmatch(r'\s*<\?xml version="1.0"\?>\s*<!DOCTYPE svg PUBLIC "[^"]+"\s+"[^"]+">\s*'
                         r'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ([1-9]\d{0,3}) ([1-9]\d{0,3})">\s*'
                         r'<rect width="\1" height="\2" style="fill:(red|green);" />\s*</svg>\s*',
                         path.read_text(encoding="utf-8"))
    if not match:
        raise ValueError("unsupported external SVG")
    return (dict(svg_ratio_only=True, image_width=int(match[1]), image_height=int(match[2])),
            0xff0000 if match[3] == "red" else 0x008000)
