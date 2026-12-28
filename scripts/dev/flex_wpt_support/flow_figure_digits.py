"""Apply measured upright glyph atlases to independent vertical-rl controls."""
from hashlib import sha256
from math import ceil, floor

from .position_style import PALETTE
from .reference_pixels import WIDTH, HEIGHT


def _read(tokens, count):
    if int(next(tokens, "")) != count or not 1 <= count <= 128:
        raise ValueError("missing upright digits")
    for _ in range(count):
        if next(tokens, "") != "G":
            raise ValueError("missing upright glyph")
        label = bytes.fromhex(next(tokens, "")).decode("utf-8")
        if len(label) != 1 or not "０" <= label <= "９" or int(next(tokens, "")) != 1:
            raise ValueError("expected fullwidth digit")
        x, y, w, h = (int(next(tokens, "")) for _ in range(4))
        rgb = int.from_bytes(bytes(int(next(tokens, "")) for _ in range(3)), "big")
        mask = bytes.fromhex(next(tokens, ""))
        if not (0 < w <= 64 and 0 < h <= 64 and w*h == len(mask) and any(mask)):
            raise ValueError("invalid figure atlas mask")
        yield dict(label=label, bounds=[x, y, w, h], rgb=rgb, alpha_sha256=sha256(mask).hexdigest()), mask


def _paint(image, info, mask):
    x, y, w, h = info["bounds"]
    if x < 0 or y < 0 or x+w > WIDTH or y+h > HEIGHT:
        raise ValueError("upright glyph overflows capture")
    ink = info["rgb"].to_bytes(3, "big")
    for i, alpha in enumerate(mask):
        base = 3 * ((y + i//w) * WIDTH + x + i%w)
        for k, color in enumerate(ink):
            image[base+k] = (alpha * color + (255-alpha) * image[base+k] + 127)//255


def apply(case, actual, control, raw):
    tokens = iter(raw.split())
    width, height = float(next(tokens, "")), float(next(tokens, ""))
    if width != 16 or not 0 < height <= 24:
        raise ValueError("unsupported fullwidth metrics")
    observed, fixed = [], []
    for glyph, mask in _read(tokens, 6 * len(case["labels"])):
        _paint(actual, glyph, mask)
        observed.append(glyph)
    probes = {item["label"]: (item, mask) for item, mask in _read(tokens, 10)}
    if (len({pair[1] for pair in probes.values()}) != 10 or next(tokens, None) is not None):
        raise ValueError("missing, duplicate, or fallback-only digit probes")
    # Reference: inline-start is top, successive <br> lines progress left.
    pitch = ceil(height)
    for text, ink, mode, (x, y, w, h, _) in case["reference_labels"]:
        lines = text.split("\0")
        if mode != "vertical-rl" or len(lines) != 2 or any(len(line)*width != h for line in lines):
            raise ValueError("unsupported vertical text control")
        for col, run in enumerate(lines):
            left = x + w - (col+1)*pitch + floor((pitch-width)/2)
            for row, digit in enumerate(run):
                origin, mask = probes[digit]
                a, b, gw, gh = origin["bounds"]
                top = y + row*width + floor((width-height)/2)
                glyph = dict(origin, rgb=PALETTE[ink], bounds=[int(left+a), int(top+b), gw, gh])
                _paint(control, glyph, mask)
                fixed.append(glyph)
    return observed, fixed
