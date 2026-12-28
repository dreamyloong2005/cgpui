"""Require real Flex paint as well as the existing independent geometry checks."""
from . import position_ink_draw, position_ink_pixels, position_pixels
from .position_ink_source import requests, styles
from .protocol import rectangles

__all__ = ["requests", "compare_paint"]


def _caption(case, frames, streams):
    actual, advance = [], 0
    for i, (layer, boxes, stream) in enumerate(zip(case["layers"], frames, streams, strict=True)):
        # Only the flex tree moves with its flowed origin. A sibling with
        # negative z-index is drawn at the caption-relative origin first.
        base = len(case.get("backdrop", [])) if i == 0 else 0
        origin = layer["x"], layer["y"] + advance
        actual.extend(position_ink_draw.native(stream, layer["colors"], origin, base))
        advance += layer["advance"] if "advance" in layer else boxes[0][3] + layer["below"]
    yield actual, [(case["expected"], 1)]


def _panels(case, streams):
    for stream, source, fixed, paints in zip(streams, styles(case), case["expected"],
                                             case["position_controls"], strict=True):
        yield list(position_ink_draw.native(stream, source)), list(position_ink_draw.control(fixed, paints))


def compare_paint(case, results):
    if case["comparison"] == "positioned-scroll-reflow" or "position_items" in case:
        from . import position_text_ink
        return position_text_ink.compare(case, results)
    frames, streams = [], []
    for box, (_, value) in zip(case["boxes"], results, strict=True):
        layout, stream = value.split("|")
        frames.append(rectangles(box, layout))
        streams.append(stream)
    result = position_pixels.compare(case, frames)
    panels = _caption(case, frames, streams) if "layers" in case else _panels(case, streams)
    record = position_ink_pixels.compare(panels)
    result["position_ink"] = dict(record, streams=streams)
    if not record["match"]:
        result.update(status="failed", reason="native positioned paint differs")
    return result
