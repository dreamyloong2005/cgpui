"""Analytic Progress bar assertion for an authorized same-ticket CG1 capture."""
from math import ceil, floor

from preview_client import coordinates, validate_frame
from preview_region import EDGE_PX, compare_region, rgba


def bar_region(reply):
    """Return the interior [x,y,width,height] and absolute fill edge in framebuffer pixels."""
    f = reply.fields
    if (reply.status != 'ok' or len(reply.pixels) > 16 * 1024 * 1024 or 'demo/controls' in f
            or f.get('percent') not in ('25', '75')):
        raise ValueError('Expected a fixed Progress capture')
    validate_frame(f, True, reply.pixels)
    width, height = int(f['width']), int(f['height'])
    vw, vh = coordinates(f['viewport'], 2)
    dpi = float(f['dpi'])
    x, y, w, h = coordinates(f['demo/bar'], 4)
    sx, sy, sw, sh = coordinates(f['demo/slider'], 4)
    if (abs(vw * dpi - width) > 1 or abs(vh * dpi - height) > 1
            or abs(x - (vw / 2 - 50)) > .0001 or abs(y - (vh / 2 - 24)) > .0001 or (w, h) != (100, 20)
            or x < 0 or y < 0 or x + w > vw or y + h > vh
            or sx < 0 or sy < y + h or sx + sw > vw or sy + sh > vh):
        raise ValueError('Unexpected Progress geometry')

    # Use this ticket's actual extents, not a rounded nominal DPI or a previous tree.
    dx, dy = width / vw, height / vh
    left, top = ceil(x * dx) + EDGE_PX, ceil(y * dy) + EDGE_PX
    right, bottom = floor((x + w) * dx) - EDGE_PX, floor((y + h) * dy) - EDGE_PX
    split = (x + int(f['percent'])) * dx
    if (bottom <= top or left + .5 >= split - EDGE_PX or right - .5 <= split + EDGE_PX):
        raise ValueError('Insufficient solid coverage')
    return [left, top, right - left, bottom - top], split


def check_bar(reply, fill, output):
    """Compare solid pixels in ticket encoding. Ignore only the fill/track seam."""
    region, split = bar_region(reply)
    color = rgba(fill, reply.fields['encoding'])

    def sample(x, _y):
        return (color if x < split else b'\x00\x00\xff\xff'), abs(x - split) <= EDGE_PX

    return compare_region(reply, output, region, sample)
