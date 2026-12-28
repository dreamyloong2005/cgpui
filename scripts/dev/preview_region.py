"""Compare only prevalidated ticket interiors; never write a full frame."""
from dataclasses import replace

from preview_image import export

TOLERANCE = 2
EDGE_PX = 1


def rgba(fill, encoding):
    if not isinstance(fill, tuple) or len(fill) != 3 or any(type(c) is not int or not 0 <= c <= 255 for c in fill):
        raise ValueError('Expected a linear RGB byte triple')

    def srgb(c):
        v = c / 255
        return round(255 * (12.92 * v if v <= .0031308 else 1.055 * v ** (1 / 2.4) - .055))

    channels = fill if encoding == 'linear' else map(srgb, fill)
    return bytes((*channels, 255))


def compare_region(reply, output, region, sample):
    """sample(x, y) supplies an encoded RGBA value and mask at each framebuffer pixel center."""
    left, top, width, height = region
    stride = int(reply.fields['width'])
    encoding = reply.fields['encoding']
    expected, actual, diff = bytearray(), bytearray(), bytearray()
    mismatched = ignored = 0
    for y in range(top, top + height):
        for x in range(left, left + width):
            color, masked = sample(x + .5, y + .5)
            offset = 4 * (y * stride + x)
            pixel = reply.pixels[offset:offset + 4]
            expected.extend(color)
            actual.extend(pixel)
            if masked:
                ignored += 1
                diff.extend((128, 128, 128, 255))
            elif any(abs(a - b) > TOLERANCE for a, b in zip(color, pixel, strict=True)):
                mismatched += 1
                diff.extend((255, 0, 255, 255))
            else:
                diff.extend((0, 0, 0, 255))
    if mismatched:
        fields = dict(width=str(width), height=str(height), encoding=encoding)
        for name, pixels in [('expected', expected), ('actual', actual), ('diff', diff)]:
            export(output / (name + '.png'), replace(reply, fields=fields, pixels=bytes(pixels)))
    return dict(region=region, checked=width * height - ignored, ignored=ignored, mismatched=mismatched,
                encoding=encoding, edge_px=EDGE_PX, tolerance=TOLERANCE)
