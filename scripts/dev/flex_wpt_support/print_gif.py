"""Decode the pixels of a bounded, single-frame GIF in the verified print corpus."""
from base64 import b64decode
from io import BytesIO
from struct import unpack


def _indices(data, bits, pixels):
    if not 2 <= bits <= 8:
        raise ValueError("unsupported GIF code size")
    clear = 1 << bits
    offset = 0
    out = bytearray()
    width, table, prev = bits + 1, [], b""
    while offset + width <= len(data) * 8:
        start = offset // 8
        code = (int.from_bytes(data[start:start+3], "little") >> (offset % 8)) & ((1 << width) - 1)
        offset += width
        if code == clear:
            table = [bytes([i]) for i in range(clear)] + [b"", b""]
            width, prev = bits + 1, b""
            continue
        if code == clear + 1:
            if len(out) == pixels:
                return out
            break
        if code < len(table):
            entry = table[code]
        elif code == len(table) and prev:
            entry = prev + prev[:1]
        else:
            raise ValueError("invalid GIF dictionary entry")
        if len(out) + len(entry) > pixels:
            raise ValueError("too many GIF pixels")
        out.extend(entry)
        if prev and len(table) < 4096:
            table.append(prev + entry[:1])
            if len(table) == 1 << width and width < 12:
                width += 1
        prev = entry
    raise ValueError("incomplete GIF")


def decode(encoded):
    if len(encoded) > 131072:
        raise ValueError("oversized GIF data")
    stream = BytesIO(b64decode(encoded, validate=True))

    def read(n):
        data = stream.read(n)
        if len(data) != n:
            raise ValueError("truncated GIF")
        return data

    if read(6) not in (b"GIF87a", b"GIF89a"):
        raise ValueError("not a GIF")
    w, h, flags, _, aspect = unpack("<HHBBB", read(7))
    if not (flags & 128 and not aspect and 0 < min(w, h) <= max(w, h) <= 256):
        raise ValueError("unsupported logical screen")
    colors = [read(3) for _ in range(2 << (flags & 7))]
    tag = read(1)
    transparent = None
    if tag == b"!":
        if read(2) != b"\xf9\x04":
            raise ValueError("unexpected GIF extension")
        control, _, key, terminator = unpack("<BHBB", read(5))
        if terminator or control & 2:
            raise ValueError("unexpected graphic control")
        if control & 1:
            transparent = key
        tag = read(1)
    if tag != b"," or unpack("<HHHHB", read(9)) != (0, 0, w, h, 0):
        raise ValueError("expected one full-screen non-interlaced frame")
    bits = read(1)[0]
    data = bytearray()
    while n := read(1)[0]:
        data.extend(read(n))
    if stream.read() != b";":
        raise ValueError("extra GIF frames or missing trailer")
    indices = _indices(data, bits, w * h)
    if max(indices) >= len(colors):
        raise ValueError("GIF palette index out of range")
    pixels = b"".join(colors[i] + bytes([0 if i == transparent else 255]) for i in indices)
    return w, h, pixels
