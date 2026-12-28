"""Ideal 1x, single-sample coverage for opaque axis-aligned SolidRect paints.

Caller must exclude clips, transforms, borders, shaped text and nonuniform images.
Native Ahem runs consist of solid rectangles rather than glyph commands. This is a
coverage model of native float vertices, not a capture of a GPU framebuffer.
"""
import math
import struct


def _float32(value):
    return struct.unpack("<f", struct.pack("<f", value))[0]


def _boundary(edge, authored):
    # [left, right) contains center i+0.5 for integer indices in
    # [ceil(left-0.5), ceil(right-0.5)). Do not guess ownership when
    # rasterizer subpixel quantization could matter near the center.
    if abs(edge - math.floor(edge) - .5) <= 1 / 256:
        raise ValueError("fractional paint edge near a pixel center")
    index = math.ceil(edge - .5)
    if index != math.ceil(authored - .5):
        raise ValueError("fractional paint conversion changes pixel coverage")
    return index


def _interval(origin, extent):
    # Match build_solid_rect_geometry: add the float size to the float
    # origin, then round the far vertex to float. Never round widths.
    start = _float32(origin)
    end = _float32(start + _float32(extent))
    left = _boundary(start, origin)
    return left, _boundary(end, origin + extent) - left


def validate(rectangles: list[list[float]]) -> None:
    """Validate every command before choosing an edge comparison."""
    if type(rectangles) is not list or len(rectangles) > 10000:
        raise ValueError("expected a list of at most 10000 paint rectangles")
    # Validate the whole stream before classifying any edge as unsupported.
    for rect in rectangles:
        if type(rect) is not list or len(rect) != 7:
            raise ValueError("expected [x, y, width, height, r, g, b]")
        for i, v in enumerate(rect[:4]):
            if type(v) not in (int, float) or not -(2**31 - 1) <= v <= 2**31 - 1 or (i >= 2 and v < 0):
                raise ValueError("invalid paint coordinate or size")
        for byte in rect[4:]:
            if type(byte) not in (int, float) or not 0 <= byte <= 255 or int(byte) != byte:
                raise ValueError("invalid RGB byte")


def sample(rectangles: list[list[float]]) -> list[list[int]]:
    """Return covered integer runs in paint order, before viewport clipping."""
    validate(rectangles)
    result = []
    for x, y, width, height, r, g, b in rectangles:
        left, w = _interval(x, width)
        top, h = _interval(y, height)
        result.append([left, top, w, h, int(r), int(g), int(b)])
    return result


def coverage(case, rectangles):
    """Only apply single-sample coverage to actual solid fills, including
    AhemBox's contiguous runs. Preserve all unrounded native data in reports."""
    from . import protocol
    if not any(not float(v).is_integer() for r in rectangles for v in r[:4]):
        return rectangles
    boxes = [case["context"], *protocol.flatten(case["children"])]
    for box in boxes:
        if any(key.startswith(("stroke_", "border_")) for key in box):
            return rectangles
        # build_image_vertices uses the same float corners and triangles as
        # build_solid_rect_geometry. Only an opaque constant texture stays
        # invariant under resampling. Native paint also rejects tint and crop.
        asset = {key for key in box if key.startswith("image_")}
        if asset and asset != {"image_width", "image_height", "image_r", "image_g", "image_b"}:
            return rectangles
    return sample(rectangles)
