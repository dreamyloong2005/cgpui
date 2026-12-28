"""Original 4:2:0 media.sync artwork encoded as independent baseline JPEG pictures.

Each 8x8 block is constant. Its only nonzero DCT coefficient is DC, equal
to eight times the level shift. Quantizing by 8 preserves the exact level.
"""

from struct import pack

from .content import FPS, FRAME_COUNT

WIDTH, HEIGHT = 128, 80


def _segment(marker: int, data: bytes) -> bytes:
    return pack(">BBH", 0xff, marker, len(data) + 2) + data


def _header() -> bytes:
    jfif = _segment(0xe0, b"JFIF\0\x01\x01\x00\x00\x01\x00\x01\x00\x00")
    quant = _segment(0xdb, bytes(1) + bytes([8]) * 64)
    frame = _segment(0xc0, pack(">BHHB", 8, HEIGHT, WIDTH, 3) +
                     bytes([1, 0x22, 0, 2, 0x11, 0, 3, 0x11, 0]))
    # DC categories 0..8 have four-bit canonical codes. AC only needs EOB (0).
    dc = bytes([0, 0, 0, 0, 9]) + bytes(12) + bytes(range(9))
    ac = bytes([0x10, 1]) + bytes(16)
    scan = _segment(0xda, bytes([3, 1, 0, 2, 0, 3, 0, 0, 63, 0]))
    return b"\xff\xd8" + jfif + quant + frame + _segment(0xc4, dc + ac) + scan


def _block(delta: int) -> str:
    size = abs(delta).bit_length()
    value = delta if delta >= 0 else (1 << size) - 1 + delta
    magnitude = f"{value:0{size}b}" if size else ""
    return f"{size:04b}" + magnitude + "0"


def _tile(x: int, y: int, frame: int) -> tuple[list[int], int, int]:
    """One 16x16 MCU: four luma levels in raster order, one Cb and one Cr."""
    second, tick = divmod(frame, FPS)
    if y == 0:
        # Six teal/amber segments, one per second, with neutral end caps.
        if x == second + 1:
            return [216] * 4, 52, 154
        if 1 <= x <= 6:
            return [68, 68, 96, 96], 139, 99
        return [48] * 4, 128, 128
    if y == 2:
        if x == 6:
            return [240 if tick == 0 else 64] * 4, 128, 128
        # Eight binary digits, least significant bit on the left.
        levels = []
        for column in (2 * x, 2 * x + 1):
            if 1 <= column <= 8:
                levels.append(224 if frame & (1 << (column - 1)) else 40)
            else:
                levels.append(24)
        return levels * 2, 128, 128
    if y == 3:
        end = (frame + 1) * 16 // FRAME_COUNT
        return [24, 24, 152 if x * 2 < end else 40, 152 if x * 2 + 1 < end else 40], 128, 128
    return [16 if y == 4 else 24] * 4, 128, 128


def picture(frame: int) -> bytes:
    y = cb = cr = 128
    bits = []
    for row in range(HEIGHT // 16):
        for col in range(WIDTH // 16):
            luma, blue, red = _tile(col, row, frame)
            for level in luma:
                bits.append(_block(level - y))
                y = level
            bits.extend((_block(blue - cb), _block(red - cr)))
            cb, cr = blue, red
    scan = "".join(bits)
    scan += "1" * (-len(scan) % 8)
    payload = int(scan, 2).to_bytes(len(scan) // 8, "big")
    return _header() + payload.replace(b"\xff", b"\xff\0") + b"\xff\xd9"
