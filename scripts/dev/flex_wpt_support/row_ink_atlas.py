"""Position a native word atlas on a separately measured CSS control."""
import math

from .visual_pixels import _rect


def _mask(tokens, space):
    x, y, w, h, rgb = _rect(tokens)
    mask = next(tokens, "")
    if (any(rgb) or not all(v.is_integer() for v in (x, y, w, h)) or max(w, h) > 256
            or len(mask) != 2*w*h or not (any(bytes.fromhex(mask)) or space and mask == "00")):
        raise ValueError("invalid atlas coverage")
    return int(x), int(y), int(w), int(h), mask


def word(stream, label, left, top, rgb=0, *, sideways=False, text_spaces=False):
    tokens = iter(stream.split())
    if next(tokens, "") != "atlas":
        raise ValueError("missing subpixel atlas")
    count = int(next(tokens, ""))
    if not 1 <= count <= 64:
        raise ValueError("invalid isolated glyph count")
    pens = [(float(next(tokens, "")), float(next(tokens, ""))) for _ in range(count)]
    name = label.encode("ascii").hex()
    variants = []
    for _ in range(4):
        if (next(tokens, "") != "G" or next(tokens, "") != name
                or int(next(tokens, "")) != count):
            raise ValueError("unrelated atlas word")
        variants.append([_mask(tokens, text_spaces and count == len(label) and label[i] == " ")
                         for i in range(count)])
    if next(tokens, None) is not None:
        raise ValueError("extra atlas fields")
    fields = ["G", name, count]
    for i, (x, baseline) in enumerate(pens):
        if not all(math.isfinite(v) and abs(v) <= 4096 for v in (x, baseline)):
            raise ValueError("invalid isolated pen")
        # Per glyph, not per word: a pen near 1px carries into the next
        # column. C++ rounds half away from zero on the baseline axis.
        pen, phase = divmod(math.floor(4*(left+x) + 0.5), 4)
        y = top + baseline
        row = math.floor(y+0.5) if y >= 0 else math.ceil(y-0.5)
        dx, dy, w, h, mask = variants[phase][i]
        x, y = pen+dx, row+dy
        if sideways:
            # Clockwise Latin in vertical writing. Rotate each glyph's
            # coverage in device space after selecting its inline phase.
            data = bytes.fromhex(mask)
            mask = bytes(a for col in range(w) for a in data[col::w][::-1]).hex()
            x, y, w, h = -y-h, x, h, w
        fields.extend([x, y, w, h, *rgb.to_bytes(3, "big"), mask])
    return " ".join(map(str, fields))
