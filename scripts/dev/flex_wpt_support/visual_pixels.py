"""Composite CGPUI commands at 1x on white, including real atlas coverage."""
from hashlib import sha256
import math
from struct import pack
import zlib


def _png(w, h, pixels):
    def chunk(code, payload):
        return pack(">I", len(payload)) + code + payload + pack(">I", zlib.crc32(code + payload))
    rows = b"".join(b"\0" + pixels[i:i + 3*w] for i in range(0, len(pixels), 3*w))
    header = pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b"")


def _rect(tokens):
    x, y, w, h = (float(next(tokens, "nan")) for _ in range(4))
    if not all(math.isfinite(v) and abs(v) <= 4096 for v in (x, y, w, h)) or w <= 0 or h <= 0:
        raise ValueError("invalid native paint bounds")
    rgb = bytes(int(next(tokens, "")) for _ in range(3))
    return x, y, w, h, rgb


def render(host, stream, *, expanded_strokes=False, text_spaces=False):
    x, y, w, h = host
    if x or y or not (0 < w <= 2048 and 0 < h <= 1024):
        raise ValueError("invalid visual viewport")
    # Isolated panels allow visible overflow, e.g. a negative left bearing
    # or an ascender/descender taller than the last fixed-height item.
    pad = 8
    width, height = math.ceil(w) + 2*pad, math.ceil(h) + 2*pad
    data = bytearray(b"\xff" * (width * height * 3))
    tokens = iter(stream.split())
    count = int(next(tokens, ""))
    if not 1 <= count <= (4096 if expanded_strokes else 128):
        raise ValueError("invalid paint count")
    glyphs, rectangles = [], []
    for _ in range(count):
        tag = next(tokens, "")
        if tag in ("R", "B"):
            edge = float(next(tokens, "")) if tag == "B" else 0
            x, y, w, h, rgb = _rect(tokens)
            if tag == "B" and not 0 < edge <= min(w, h) / 2:
                raise ValueError("invalid native border")
            rectangles.append(dict(bounds=[x, y, w, h], border=edge, rgb=rgb.hex()))
            # Sample the pixel centres. Keep subpixel geometry in the report.
            def snap(v):
                return math.ceil(v - 0.5)
            x, y = x + pad, y + pad
            if x < 0 or y < 0 or x+w > width or y+h > height:
                raise ValueError("paint outside visual capture")
            for j in range(snap(y), snap(y+h)):
                for i in range(snap(x), snap(x+w)):
                    if edge and x+edge <= i+0.5 < x+w-edge and y+edge <= j+0.5 < y+h-edge:
                        continue
                    at = (j*width + i)*3
                    data[at:at+3] = rgb
            continue
        if tag != "G":
            raise ValueError("unknown native visual ink")
        word = bytes.fromhex(next(tokens, "")).decode("ascii")
        n = int(next(tokens, ""))
        if not word or not 1 <= n <= 64:
            raise ValueError("invalid native glyph count")
        for index in range(n):
            x, y, w, h, rgb = _rect(tokens)
            if not all(v.is_integer() for v in (x, y, w, h)) or max(w, h) > 256:
                raise ValueError("invalid native glyph placement")
            x, y, w, h = map(int, (x, y, w, h))
            mask = bytes.fromhex(next(tokens, ""))
            # Full ASCII LabelElement runs retain advance-only spaces. Only
            # a one-to-one glyph mapping can identify their 1x1 empty upload.
            space = text_spaces and n == len(word) and word[index] == " " and mask == b"\0"
            if len(mask) != w*h or not (any(mask) or space):
                raise ValueError("invalid native glyph coverage")
            for pos, alpha in enumerate(mask):
                if not alpha:
                    continue
                i, j = x + pad + pos % w, y + pad + pos // w
                if not (0 <= i < width and 0 <= j < height):
                    raise ValueError("ink outside visual capture")
                at = (j*width + i)*3
                for k, c in enumerate(rgb):
                    data[at+k] = (c*alpha + data[at+k]*(255-alpha) + 127)//255
        glyphs.append(word)
    if next(tokens, None) is not None or data.count(255) == len(data):
        raise ValueError("extra or empty native paint")
    png = _png(width, height, data)
    return png, dict(width=width, height=height, padding=pad, glyph_runs=glyphs, rectangles=rectangles,
                     sha256=sha256(png).hexdigest())
