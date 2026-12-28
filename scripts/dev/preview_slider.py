"""Opaque-center assertion for the authorized 25% Progress single-slider scene."""
from math import ceil, floor, hypot

from preview_client import coordinates, validate_frame
from preview_region import EDGE_PX, compare_region, rgba


def slider_region(reply):
    """Use only this capture's geometry. Never crop an editor or a different layout."""
    f = reply.fields
    if (reply.status != 'ok' or len(reply.pixels) > 16 * 1024 * 1024
            or f.get('children') != 'demo/slider:slider' or f.get('editing') != '0'
            or f.get('focused') != '0' or f.get('percent') != '25'):
        raise ValueError('Expected a single Progress slider capture')
    validate_frame(f, True, reply.pixels)
    width, height = int(f['width']), int(f['height'])
    vw, vh = coordinates(f['viewport'], 2)
    dpi = float(f['dpi'])
    slider = coordinates(f['demo/slider'], 4)
    if ((vw, vh) != (400, 240) or slider != (136, 148, 128, 24)
            or coordinates(f['demo/controls'], 4) != slider
            or coordinates(f['demo/bar'], 4) != (150, 96, 100, 20)
            or abs(vw * dpi - width) > 1 or abs(vh * dpi - height) > 1):
        raise ValueError('Unexpected slider geometry')

    # Include cleared old track at x=120. Exclude the upper and lower AA edges.
    dx, dy = width / vw, height / vh
    left, right = ceil(116 * dx), floor(268 * dx)
    top, bottom = ceil(158 * dy) + EDGE_PX, floor(162 * dy) - EDGE_PX
    if bottom <= top or right <= left:
        raise ValueError('Insufficient solid coverage')
    return [left, top, right - left, bottom - top], dx, dy


def _sample(x, y, colors, scale):
    """Signed distances in logical units to the 14 px thumb and rounded track cap."""
    background, fill, thumb, track = colors
    thumb_edge = hypot(x - 168, y - 160) - 7
    cap = hypot(x - 262, y - 160) - 2 if x >= 262 else -2
    masked = min(abs(thumb_edge), abs(cap), abs(x - 136)) * scale <= EDGE_PX
    if thumb_edge < 0:
        return thumb, masked
    if x < 136 or cap > 0:
        return background, masked
    return (fill if x < 168 else track), masked


def check_slider(reply, fill, output):
    """Check the cleared background, fill, thumb and track. Export only a failed strip."""
    region, dx, dy = slider_region(reply)
    colors = [rgba(c, reply.fields['encoding']) for c in ((20, 26, 40), fill, (237, 242, 255), (62, 77, 99))]
    scale = min(dx, dy)
    return compare_region(reply, output, region, lambda x, y: _sample(x / dx, y / dy, colors, scale))
