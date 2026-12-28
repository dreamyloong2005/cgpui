"""Read the intrinsic dimensions of pinned raster images without sampling pixels."""
from functools import lru_cache
import struct


@lru_cache(maxsize=32)
def png_dimensions(path):
    with path.open("rb") as image:
        header = image.read(24)
    if len(header) != 24 or header[:16] != b"\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR":
        raise ValueError("expected a verified WPT PNG")
    width, height = struct.unpack(">II", header[16:])
    if not 0 < min(width, height) <= max(width, height) <= 4096:
        raise ValueError("unsupported PNG dimensions")
    return dict(image_width=width, image_height=height)
