"""Place standalone probes using only the non-Flex control's authored inputs."""
from . import self_ink_stream, visual_pixels
from .reference_blocks import BODY_WIDTH


def _words(stream, dx, dy):
    if int(dx) != dx or int(dy) != dy:
        raise ValueError("cannot translate a glyph probe by a fractional pixel")
    tokens = iter(stream.split())
    n = int(next(tokens, ""))
    if not 1 <= n <= 64:
        raise ValueError("invalid document text count")
    for _ in range(n):
        tag = next(tokens, "")
        if tag == "G":
            yield self_ink_stream._glyph(tokens, dx, dy)
        elif tag == "R":
            x, y, w, h, rgb = visual_pixels._rect(tokens)
            yield " ".join(map(str, ["R", x+dx, y+dy, w, h, *rgb]))
        else:
            raise ValueError("invalid document probe brush")
    if next(tokens, None) is not None:
        raise ValueError("extra document probe paint")


def place(case, frames, stream):
    kind = case["surface"]["document_item"]
    if kind == "columns":
        # The reference is an ordinary block with two auto margins.
        (_, _, w, h), = frames
        outside, inside = case["control_colors"]
        rule = case["text"][2]
        x, y = (BODY_WIDTH-w)/2, 0
        tiles = [[0, 0, BODY_WIDTH, h, outside], [x, y, w, h, inside],
                 [(BODY_WIDTH-rule)/2, y, rule, h, 0x00ff00]]
    else:
        tiles = case["expected"]
        x, y = tiles[1][:2]
    commands = list(self_ink_stream._rectangles(tiles, 0, 0))
    if kind != "iframe":
        commands.extend(_words(stream, x, y))
    return " ".join([str(len(commands)), *commands])
