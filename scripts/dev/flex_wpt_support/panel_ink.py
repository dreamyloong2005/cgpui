"""Decode native panel paint; require both strict geometry and viewport ink."""
from hashlib import sha256
from math import ceil

from . import gap_ink, panel_controls, protocol, reference_pixels, row_ink, self_ink, strip_ink, tile_ink
from .panel_strokes import rectangles
from .panel_surface import document, origins, viewport


def _pixels(expected, actual, height):
    check = reference_pixels.compare_ink(dict(expected=expected), actual, height)
    check.pop("actual", None)
    if "reason" in check:
        raise ValueError(check["reason"])
    return dict(check, height=height,
                actual_sha256=sha256(reference_pixels.raster(actual, height)).hexdigest(),
                control_sha256=sha256(reference_pixels.raster(expected, height)).hexdigest())


def compare(case, results, compare_boxes):
    from . import pair_ink, panel_flow, writing_ink, strip_nested_ink
    if flow := panel_flow.mode(case["surface"]):
        return panel_flow.compare(flow, case, results, compare_boxes)
    if "table" in case["surface"]:
        from . import table_ink
        return table_ink.compare(case, results, compare_boxes)
    if "paired" in case["surface"]:
        return pair_ink.compare(case, results, compare_boxes)
    if "writing" in case["surface"]:
        return writing_ink.compare(case, results, compare_boxes)
    if "self" in case["surface"]:
        return self_ink.compare(case, results, compare_boxes)
    if "nested" in case["surface"]:
        return strip_nested_ink.compare(case, results, compare_boxes)
    if case["surface"].get("gap"):
        return gap_ink.compare(case, results)
    if "tiles" in case["surface"]:
        return tile_ink.compare(case, results, compare_boxes)
    if "labels" in case["surface"]:
        return row_ink.compare(case, results, compare_boxes)
    frames, streams = [], []
    for box, (_, data) in zip(case["boxes"], results, strict=True):
        layout, paint = data.split("|")
        frames.append(protocol.rectangles(box, layout))
        streams.append(paint)
    result = compare_boxes(case, frames)
    if case["surface"].get("strips"):
        expected, actual, result["strip_ink"] = strip_ink.capture(case, frames, streams, rectangles)
        if not all(row["match"] for row in result["strip_ink"]):
            result["status"] = "failed"
    else:
        expected = list(document(panel_controls.compose(case), (0, 0)))
        pairs = zip(origins(case, frames), streams, strict=True)
        actual = list(document((rect for origin, stream in pairs for rect in rectangles(stream, origin)), (0, 0)))
    return finish(result, expected, actual, streams)


def finish(result, expected, actual, streams):
    # Both surfaces come from the same paint commands. Compare the union
    # of vertical ink extents before clipping to the default WPT viewport.
    height = max([reference_pixels.HEIGHT] + [ceil(y+h) for _, y, _, h, _ in expected + actual])
    doc = _pixels(expected, actual, height)
    view = doc if height == reference_pixels.HEIGHT else _pixels(
        list(viewport(expected)), list(viewport(actual)), reference_pixels.HEIGHT)
    result["document_ink"] = doc
    result["viewport_ink"] = dict(view, streams=streams)
    if view["status"] != "passed" or doc["status"] != "passed":
        result["status"] = "failed"
    return result
