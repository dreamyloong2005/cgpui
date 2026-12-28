"""Use the renderer's glyph clusters, not character indices, for blank advances."""
from . import visual_pixels


def label(stream, raw, value):
    prefix, body = stream.split(" G ")
    tokens = iter(body.split())
    encoded, n = next(tokens, ""), int(next(tokens, ""))
    count, *ranges = map(int, raw.split())
    if (not 1 <= count == n <= 128 or len(ranges) != 2*n or
            bytes.fromhex(encoded).decode("ascii") != value):
        raise ValueError("invalid body label")
    pos, quads, clusters = 0, [], []
    for start, size in zip(ranges[::2], ranges[1::2], strict=True):
        if start != pos or size < 1 or start+size > len(value):
            raise ValueError("incomplete text cluster")
        clusters.append([start, size])
        pos += size
        text = value[start:pos]
        x, y, w, h, ink = visual_pixels._rect(tokens)
        if not all(v.is_integer() for v in (x, y, w, h)):
            raise ValueError("fractional body glyph")
        mask = next(tokens, "")
        if text == " ":
            if w != 1 or h != 1 or mask != "00":
                raise ValueError("invalid space mask")
        elif " " in text or not any(bytes.fromhex(mask)):
            raise ValueError("missing visible body cluster")
        else:
            quads.append([x, y, w, h, *ink, mask])
    if pos != len(value) or not quads or next(tokens, None) is not None:
        raise ValueError("incomplete body label paint")
    fields = [encoded, len(quads), *(v for q in quads for v in q)]
    return prefix + " G " + " ".join(map(str, fields)), clusters
