"""Original media.sync artwork and sound, independent of fonts and system codecs.

Frame N starts at N * 40 ms and contains audio sample frames [1920*N, 1920*(N+1)).
In decoded top-left coordinates (28,34) gives the second's RGB, (28,145) the
background, and (280,116) pulses white for exactly the audible frame.
"""

from struct import pack_into

WIDTH, HEIGHT = 320, 180
FPS, AUDIO_RATE = 25, 48_000
COLORS = ((51, 211, 186), (255, 183, 77), (112, 163, 255),
          (255, 115, 141), (179, 143, 255), (165, 214, 103))
FRAME_COUNT = FPS * len(COLORS)
BACKGROUND, MUTED, WHITE = (13, 21, 34), (41, 57, 78), (255, 255, 255)
RGB = tuple[int, int, int]

# Digitize one quarter of a sine cycle once: no floating-point rounding drift
# between hosts. Left = 1 kHz at peak 2048, right = 2 kHz at peak 1024.
_QUARTER = (0, 267, 530, 784, 1024, 1247, 1448, 1625, 1774, 1892, 1978, 2030, 2048)


def _tone(phase: int, gain: int, divisor: int) -> int:
    phase %= 48
    level = _QUARTER[12 - abs(12 - phase % 24)] * gain // (96 * divisor)
    return level if phase < 24 else -level


def pcm(frame: int) -> bytes:
    samples = AUDIO_RATE // FPS
    data = bytearray(samples * 4)
    if frame % FPS == 0:
        for i in range(samples):
            gain = min(i, samples - i - 1, 96)  # 2 ms attack and release
            pack_into("<hh", data, i * 4, _tone(i, gain, 1), _tone(i * 2, gain, 2))
    return bytes(data)


# Five-bit rows for the fixture's compact, monospaced display.
_FONT = {
    "0": (14, 17, 19, 21, 25, 17, 14), "1": (4, 12, 4, 4, 4, 4, 14),
    "2": (14, 17, 1, 2, 4, 8, 31), "3": (30, 1, 1, 14, 1, 1, 30),
    "4": (2, 6, 10, 18, 31, 2, 2), "5": (31, 16, 16, 30, 1, 1, 30),
    "6": (14, 16, 16, 30, 17, 17, 14), "7": (31, 1, 2, 4, 8, 8, 8),
    "8": (14, 17, 17, 14, 17, 17, 14), "9": (14, 17, 17, 15, 1, 1, 14),
    "A": (14, 17, 17, 31, 17, 17, 17), "C": (15, 16, 16, 16, 16, 16, 15),
    "D": (30, 17, 17, 17, 17, 17, 30), "E": (31, 16, 16, 30, 16, 16, 31),
    "F": (31, 16, 16, 30, 16, 16, 16), "I": (14, 4, 4, 4, 4, 4, 14),
    "M": (17, 27, 21, 21, 17, 17, 17), "N": (17, 25, 21, 21, 19, 17, 17),
    "O": (14, 17, 17, 17, 17, 17, 14), "R": (30, 17, 17, 30, 20, 18, 17),
    "S": (15, 16, 16, 14, 1, 1, 30), "T": (31, 4, 4, 4, 4, 4, 4),
    "Y": (17, 17, 10, 4, 4, 4, 4), ":": (0, 4, 4, 0, 4, 4, 0),
    " ": (0,) * 7,
}


def canvas(width: int, height: int):
    image = bytearray(bytes(BACKGROUND[::-1]) * (width * height))

    def rect(x: int, y: int, w: int, h: int, rgb: RGB) -> None:
        # Translate the top-left design to bottom-up BGR24 DIB scanlines.
        row = bytes(rgb[::-1]) * w
        for line in range(height - y - h, height - y):
            offset = (line * width + x) * 3
            image[offset:offset + len(row)] = row

    def text(x: int, y: int, value: str, size: int, ink: RGB) -> None:
        for char in value:
            for j, row in enumerate(_FONT[char]):
                for i in range(5):
                    if row & (16 >> i):
                        rect(x + i * size, y + j * size, size, size, ink)
            x += 6 * size

    return image, rect, text


def dib(frame: int) -> bytes:
    second, tick = divmod(frame, FPS)
    accent = COLORS[second]
    image, rect, text = canvas(WIDTH, HEIGHT)
    rect(16, 16, 76, 122, accent)
    for i, height in enumerate((10, 26, 42, 20, 58, 32, 14)):
        rect(28 + i * 8, 66 - height // 2, 4, height, BACKGROUND)
    text(31, 108, "SYNC", 2, BACKGROUND)
    text(109, 18, "TIMECODE", 2, accent)
    text(109, 43, f"00:00:{second:02d}:{tick:02d}", 3, WHITE)
    for i, color in enumerate(COLORS):
        rect(109 + 33 * i, 80, 30, 5, color if i == second else MUTED)
    text(109, 109, f"FRAME {frame:03d}", 2, WHITE)
    rect(256, 103, 48, 26, WHITE if not tick else MUTED)
    rect(16, 154, 288, 8, MUTED)
    rect(16, 154, 288 * (frame + 1) // FRAME_COUNT, 8, accent)
    return bytes(image)
