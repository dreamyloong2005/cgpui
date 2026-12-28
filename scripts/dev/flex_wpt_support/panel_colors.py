"""Opaque named colors admitted by the panel adapters."""
from .position_style import PALETTE

_COLORS = PALETTE | dict(aqua=0x00ffff, lightgreen=0x90ee90, lightgray=0xd3d3d3, lightgrey=0xd3d3d3,
                         turquoise=0x40e0d0, coral=0xff7f50, violet=0xee82ee, bisque=0xffe4c4, olive=0x808000)


def color(value):
    if value is None:
        return -1
    if value not in _COLORS or _COLORS[value] is None:
        raise ValueError("unknown panel color")
    return _COLORS[value]
