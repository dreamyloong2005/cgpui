"""Serialize border brushes and expand observed strokes into painted edges."""
from .panel_colors import color
from .panel_commands import commands
from .panel_surface import sides, tile


def fields(shell, keys):
    for i, (fill, edges) in enumerate([shell, *keys]):
        yield color(fill)
        strokes = {stroke for _, _, stroke in edges.values()}
        if len(strokes) > 1:
            raise ValueError("multiple border colors")
        yield color(next(iter(strokes), None))
        if i:
            yield -1


def rectangles(stream, origin, styles=None):
    strokes = iter(styles) if styles is not None else None
    for edge, (x, y, w, h), rgb in commands(stream):
        rect = [x+origin[0], y+origin[1], w, h]
        if edge:
            yield from sides(rect, [edge]*4, rgb, next(strokes, "") if strokes is not None else "solid")
        else:
            yield from tile(rect, rgb)
    if strokes is not None and next(strokes, None) is not None:
        raise ValueError("extra paint or missing stroke")
