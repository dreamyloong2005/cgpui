"""Decode native PaintList entries; clip the drawing, never the reference."""
from math import isfinite
from . import square_border


def decode(ink, raw, asset=None, *, trace=None):
    values = iter(raw.split())

    def take():
        value = next(values, None)
        if value is None:
            raise ValueError("truncated drawing")
        return value

    def number(size=False):
        n = float(take())
        if not isfinite(n) or size and n < 0:
            raise ValueError("invalid drawing coordinate")
        return n

    def rect():
        return number(), number(), number(True), number(True)

    width, height, count = number(True), number(True), int(take())
    colors = square_border.palette(ink, asset)
    if count != colors.total() + int(asset is not None):
        raise ValueError("unexpected PaintList length")
    commands = []
    for _ in range(count):
        bounds = rect()
        tag = take()
        if tag in ("I", "Z"):
            opacity = 0 if tag == "Z" else 1
            if (not asset or "bounds" in asset or int(take()) != asset["id"] or
                    [number(True), number(True)] != asset["size"] or opacity != asset["opacity"]):
                raise ValueError("invalid image command")
            brush = asset["rgb"] if opacity else None
        else:
            brush = (number(True), int(take()), int(take())) if tag == "B" else int(tag)
            if colors[brush] < 1 or isinstance(brush, int) and not 0 <= brush <= 0xffffff:
                raise ValueError("invalid paint command")
            colors[brush] -= 1
        clipped = int(take())
        if clipped not in (0, 1):
            raise ValueError("invalid clip flag")
        clip = rect() if clipped else None
        if trace is not None:
            if not isinstance(brush, int) or tag in ("I", "Z"):
                raise ValueError("expected rectangular fills in gradient trace")
            trace.append(dict(bounds=list(bounds), clip=list(clip) if clip else None, rgb=brush))
        if tag in ("I", "Z"):
            asset.update(bounds=list(bounds), clip=clip, opacity=opacity)
        if brush is not None:
            commands.extend(square_border.clipped(bounds, brush, clip))
    if asset and "bounds" not in asset:
        raise ValueError("missing image draw")
    if next(values, None) is not None:
        raise ValueError("unexpected trailing drawing data")
    return width, height, commands
