"""Place isolated atlas masks at the block, float or anchor control's coordinates."""
from .visual_pixels import _rect
from . import row_ink_atlas, row_format_control


def _paint(tag, rect, rgb):
    return " ".join(map(str, [tag, *rect, *rgb.to_bytes(3, "big")]))


def _word(stream, word, x, y):
    tokens = iter(stream.split())
    if next(tokens, "") != "1" or next(tokens, "") != "G":
        raise ValueError("missing independent word")
    name = next(tokens, "")
    count = int(next(tokens, ""))
    if bytes.fromhex(name).decode("ascii") != word or not 1 <= count <= 64:
        raise ValueError("unrelated word probe")
    fields = ["G", name, str(count)]
    for _ in range(count):
        dx, dy, w, h, color = _rect(tokens)
        if any(color):
            raise ValueError("non-black word probe")
        fields.extend(map(str, [x + dx, y + dy, w, h, *color, next(tokens, "")]))
    if next(tokens, None) is not None:
        raise ValueError("extra word data")
    return " ".join(fields)


def stream(panel, frames, probes, sizes):
    host, *rects = frames
    commands = []
    if panel["fill"] >= 0:
        commands.append(_paint("R", host, panel["fill"]))
    if panel["border"]:
        commands.append(_paint("B 1", host, 0))
    words = []
    for item, rect in zip(panel["items"], rects, strict=True):
        if not sizes and not all(float(value).is_integer() for value in rect):
            raise ValueError("fractional control requires subpixel glyph probes")
        if item["fill"] >= 0:
            commands.append(_paint("R", rect, item["fill"]))
        if panel.get("formatted"):
            words.append(row_format_control.label(item, rect, probes))
            continue
        left = rect[0] + item["left"]
        if "right" in item:
            left = rect[0] + rect[2] - item["right"] - sizes[item["probe"]][2]
        place = row_ink_atlas.word if sizes else _word
        words.append(place(next(probes, ""), item["text"], left, rect[1]))
    return " ".join([str(len(commands)+len(words)), *commands, *words])
