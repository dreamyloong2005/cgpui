"""Inspect small, already authenticated WPT PNGs. No I/O or image rendering."""
import struct
import zlib

_SIGNATURE = b"\x89PNG\r\n\x1a\n"
_CHANNELS = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}
_ADAM7 = ((0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4),
          (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2))


def _chunks(data):
    if not isinstance(data, bytes) or len(data) > 1 << 20 or not data.startswith(_SIGNATURE):
        raise ValueError("invalid or oversized PNG")
    offset = len(_SIGNATURE)
    for i in range(2048):
        if offset + 12 > len(data):
            raise ValueError("truncated PNG chunk")
        size, tag = struct.unpack_from(">I4s", data, offset)
        end = offset + 8 + size
        if end + 4 > len(data) or (tag == b"IHDR") != (i == 0):
            raise ValueError("bad PNG header or chunk length")
        if zlib.crc32(data[offset+4:end]) != struct.unpack_from(">I", data, end)[0]:
            raise ValueError("PNG checksum mismatch")
        if tag == b"IEND":
            if size or end + 4 != len(data):
                raise ValueError("invalid PNG end")
            return
        yield tag, data[offset+8:end]
        offset = end + 4
    raise ValueError("too many PNG chunks")


def _parts(chunks, kind, depth):
    stream = bytearray()
    palette = alpha = b""
    seen = set()
    ended = False
    for tag, body in chunks:
        if tag == b"IDAT":
            if ended:
                raise ValueError("nonconsecutive PNG data")
            stream.extend(body)
        else:
            ended = b"IDAT" in seen
            if tag in seen and tag not in (b"tEXt", b"iTXt"):
                raise ValueError("duplicate PNG chunk")
            if tag == b"PLTE":
                limit = (1 << depth) if kind == 3 else 256
                if (ended or kind in (0, 4) or alpha or not body or len(body) % 3 or
                        len(body) > limit * 3):
                    raise ValueError("invalid PNG palette")
                palette = body
            elif tag == b"tRNS":
                if ended or not body or kind not in (0, 2, 3):
                    raise ValueError("invalid PNG transparency")
                if kind == 3:
                    if len(body) > len(palette) // 3:
                        raise ValueError("invalid PNG palette transparency")
                    alpha = body
                else:
                    if len(body) != 2 * _CHANNELS[kind] or any(body[::2]):
                        raise ValueError("invalid PNG transparent sample")
                    alpha = body[1::2]
                    if max(alpha) >= 1 << depth:
                        raise ValueError("out-of-range PNG transparent sample")
            elif tag in {b"tEXt", b"iTXt"}:
                if not 1 <= body.find(b"\0") <= 79:
                    raise ValueError("invalid PNG text keyword")
            elif tag in {b"tIME", b"bKGD", b"gAMA", b"pHYs", b"sRGB"}:
                background = 1 if kind == 3 else 2 if kind in (0, 4) else 6
                lengths = {b"tIME": 7, b"bKGD": background, b"gAMA": 4, b"pHYs": 9, b"sRGB": 1}
                if (len(body) != lengths[tag] or (ended and tag != b"tIME") or
                        (tag in (b"gAMA", b"sRGB") and palette) or
                        (tag == b"gAMA" and not any(body)) or (tag == b"sRGB" and body[0] > 3)
                        or (tag == b"bKGD" and kind == 3 and body[0] >= len(palette) // 3)):
                    raise ValueError("invalid PNG metadata")
            else:
                raise ValueError("unsupported PNG chunk")
        seen.add(tag)
    if not stream or (kind == 3 and not palette):
        raise ValueError("missing PNG data or palette")
    return stream, palette, alpha


def _inflate(stream, size):
    # A dimension cap alone is insufficient: the compressed payload may
    # claim more rows. Never use flush() or unbounded decompression.
    decoder = zlib.decompressobj()
    try:
        raw = decoder.decompress(stream, size + 1)
    except zlib.error as error:
        raise ValueError("bad PNG compressed data") from error
    if not decoder.eof or decoder.unused_data or decoder.unconsumed_tail or len(raw) != size:
        raise ValueError("wrong PNG data length")
    return raw


def _unfilter(method, row, previous, step):
    if method > 4:
        raise ValueError("invalid PNG filter")
    if not method:
        return
    for i in range(len(row)):
        a = row[i-step] if i >= step else 0
        b = previous[i]
        if method == 4:
            c = previous[i-step] if i >= step else 0
            p = a + b - c
            da, db, dc = abs(p-a), abs(p-b), abs(p-c)
            prediction = a if da <= db and da <= dc else b if db <= dc else c
        else:
            prediction = a if method == 1 else b if method == 2 else (a+b) // 2
        row[i] = (row[i] + prediction) & 255


def _pixels(row, width, kind, depth, palette, alpha):
    if kind in (0, 3):
        mask = (1 << depth) - 1
        for x in range(width):
            bit = x * depth
            value = (row[bit // 8] >> (8 - depth - bit % 8)) & mask
            if kind == 3:
                if 3 * value >= len(palette):
                    raise ValueError("missing PNG palette entry")
                opaque = value >= len(alpha) or alpha[value] == 255
                yield palette[3*value:3*value+3] if opaque else None
            else:
                grey = value * 255 // mask
                yield None if alpha and value == alpha[0] else bytes([grey]*3)
    else:
        step = _CHANNELS[kind]
        for i in range(0, len(row), step):
            if kind == 4:
                yield bytes([row[i]]*3) if row[i+1] == 255 else None
            else:
                rgb = bytes(row[i:i+3])
                opaque = row[i+3] == 255 if kind == 6 else rgb != alpha
                yield rgb if opaque else None


def describe(data: bytes, *, samples=False) -> dict:
    """Dimensions, uniform opaque RGB, or optional small opaque scanlines."""
    chunks = _chunks(data)
    _, header = next(chunks)
    if len(header) != 13:
        raise ValueError("invalid PNG header")
    w, h, depth, kind, compression, filters, interlace = struct.unpack(">IIBBBBB", header)
    if not (0 < w <= 2048 and 0 < h <= 2048 and w*h <= 262144):
        raise ValueError("invalid or oversized PNG dimensions")
    if (kind not in _CHANNELS or compression or filters or interlace > 1 or
            depth not in ((1, 2, 4, 8) if kind in (0, 3) else (8,))):
        raise ValueError("unsupported PNG format")
    stream, palette, alpha = _parts(chunks, kind, depth)
    bits = _CHANNELS[kind] * depth
    # Uniformity does not require reconstructing the final pixel order.
    # Decode all nonempty Adam7 passes, each with its own filter history.
    passes = [(len(range(x, w, dx)), len(range(y, h, dy)))
              for x, y, dx, dy in (_ADAM7 if interlace else [(0, 0, 1, 1)]) if x < w and y < h]
    size = sum(((width * bits + 7) // 8 + 1) * height for width, height in passes)
    raw = _inflate(stream, size)
    first, uniform, offset = None, True, 0
    pixels = bytearray() if samples and not interlace and w*h <= 4096 else None
    for width, height in passes:
        stride = (width * bits + 7) // 8
        previous = bytearray(stride)
        for _ in range(height):
            row = bytearray(raw[offset+1:offset+1+stride])
            _unfilter(raw[offset], row, previous, max(1, bits // 8))
            for pixel in _pixels(row, width, kind, depth, palette, alpha):
                if first is None:
                    first = pixel
                if pixel is None or pixel != first:
                    uniform = False
                if pixel is None:
                    pixels = None
                elif pixels is not None:
                    pixels.extend(pixel)
            previous = row
            offset += stride + 1
    result = dict(image_width=w, image_height=h)
    if uniform and first is not None:
        result.update(zip(("image_r", "image_g", "image_b"), first, strict=True))
    elif pixels is not None:
        result["texels"] = pixels.hex()
    return result
