"""Retain unclipped native masks and compose a second stream using the actual device scissor."""
from . import self_ink_stream, table_ink_glyphs, visual_pixels


class Panel:
    def __init__(self):
        self.commands, self.full, self.clips, self.words = [], [], [], []

    def glyph(self, command, clip):
        (word, color, _), visible = table_ink_glyphs.label(iter(command.split()[1:]), clip)
        if color:
            raise ValueError("unexpected scroll label color")
        self.full.append(command)
        self.words.append(word)
        self.clips.append(clip)
        if visible:
            self.commands.append(visible)

    def fill(self, rect, color, clip=None):
        x, y, w, h = rect
        if clip is not None:
            a, b, cw, ch = clip
            w = min(a+cw, x+w) - max(a, x)
            h = min(b+ch, y+h) - max(b, y)
            x, y = max(a, x), max(b, y)
            if w <= 0 or h <= 0:
                return
        self.commands.extend(self_ink_stream._rectangles([[x, y, w, h, color]], 0, 0))

    def render(self, viewport, *, uncut=False):
        parts = self.full if uncut else self.commands
        return visual_pixels.render(viewport, " ".join([str(len(parts)), *parts]))[1]

    def read(self, stream, items):
        tokens = iter(stream.split())
        count = int(next(tokens, ""))
        if not 1 <= count <= 64:
            raise ValueError("invalid scroll label command count")
        fills, offset = 0, len(self.words)
        for _ in range(count):
            tag = next(tokens, "")
            clip = None
            if tag == "C":
                clip = [float(int(next(tokens, ""))) for _ in range(4)]
                if min(clip) < 0 or max(clip) > 4096:
                    raise ValueError("invalid clip")
            elif tag != "U":
                raise ValueError("invalid scissor tag")
            kind = next(tokens, "")
            if kind == "G":
                self.glyph(self_ink_stream._glyph(tokens, 0, 0), clip)
            elif kind == "R":
                x, y, w, h, rgb = visual_pixels._rect(tokens)
                self.fill([x, y, w, h], int.from_bytes(rgb, "big"), clip)
                fills += 1
            else:
                raise ValueError("invalid scroll label command")
        if (next(tokens, None) is not None or fills != sum(i["fill"] >= 0 for i in items)
                or self.words[offset:] != [i["text"] for i in items if "text" in i]):
            raise ValueError("missing or extra scroll label paint")
