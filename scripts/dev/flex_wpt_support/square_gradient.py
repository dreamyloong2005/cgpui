"""Validate all raw draws before clipping; compare only observed ink afterward."""
from . import reference_pixels, square_commands, square_raster


def supported(case, layers, items):
    return (sum("gradient" in item for item in items) == 1 and "before" not in case
            and len(case["layers"]) == len(layers) == 1 and not any(layers[0]["offset"])
            and not any(i.get("image") or i.get("stack") or i.get("glyphs")
                        or len(i["edges"]) > 1 for i in items))


def _clip(i, ink, frames):
    clip = None
    while i >= 0:
        if ink[i].get("clip"):
            if clip is not None or ink[i]["edges"]:
                raise ValueError("unsupported nested clip")
            clip = frames[i]
        parent = ink[i].get("parent", -1)
        if parent >= i:
            raise ValueError("invalid gradient parent")
        i = parent
    return clip


def compare(case, ink, frames, raw):
    # Include text covered by same-colour backgrounds and even fully clipped
    # bands. A correct final RGB buffer alone cannot prove either of these.
    ordered, indices = [], []
    for i, (item, rect) in enumerate(zip(ink, frames, strict=True)):
        clip = _clip(i, ink, frames)
        for *bounds, rgb in square_raster.spans(rect, item, frames):
            if "gradient" in item:
                indices.append(len(ordered))
            ordered.append(dict(bounds=bounds, rgb=rgb, clip=clip))
    brushes = [dict(fill=cmd["rgb"]) for cmd in ordered]
    trace = []
    width, height, actual = square_commands.decode(brushes, raw, trace=trace)
    if frames[0] != [0, 0, width, height] or trace != ordered:
        raise ValueError("mismatched gradient order, clip, or ink bounds")
    return dict(reference_pixels.compare_ink(case, actual),
                host_bands=[trace[i] for i in indices], draws=trace)
