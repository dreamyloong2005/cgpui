"""Continuous 30-minute timecode video sized to fit one legacy AVI file."""

from .content import COLORS, FPS, MUTED, WHITE, canvas

WIDTH, HEIGHT = 128, 72
SECONDS = 30 * 60


def dib(frame: int) -> bytes:
    second, tick = divmod(frame, FPS)
    minutes, seconds = divmod(second, 60)
    accent = COLORS[second % len(COLORS)]
    image, rect, text = canvas(WIDTH, HEIGHT)
    rect(8, 6, 112, 5, accent)
    text(8, 17, "TIMECODE", 1, accent)
    text(8, 28, f"{minutes:02d}:{seconds:02d}:{tick:02d}", 2, WHITE)
    # Absolute frame number, least significant bit at the left, independently
    # decodable even when a playback probe misses one or more video frames.
    for bit in range(16):
        rect(8 + 4 * bit, 52, 4, 9, WHITE if frame & (1 << bit) else (0, 0, 0))
    rect(89, 48, 31, 16, WHITE if not tick else MUTED)
    return bytes(image)
