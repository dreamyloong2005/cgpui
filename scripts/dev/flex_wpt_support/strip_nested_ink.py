"""Compare complete nested panels plus the original unrounded layout assertions."""
from . import panel_ink, protocol, strip_ink, strip_nested_edges
from .panel_surface import document, origins


def compare(case, results, compare_boxes):
    frames, streams = [], []
    count = len(case["boxes"])
    for box, (_, raw) in zip(case["boxes"], results[:count], strict=True):
        layout, paint = raw.split("|")
        frames.append(protocol.rectangles(box, layout))
        streams.append(paint)
    result = compare_boxes(case, frames)
    if "row_controls" in case:
        from . import strip_nested_words
        return strip_nested_words.compare(case, result, streams, results[count:])
    if len(results) != count or not count:
        raise ValueError("incorrect nested panel count")
    details, actual, expected = [], [], []
    for stream, items, boxes, layers, origin, fixed in zip(
            streams, case["surface"]["nested"], frames, case["strip_controls"],
            origins(case, frames), origins(case, case["expected"]), strict=True):
        ink = list(strip_nested_edges.subject(stream, items, boxes))
        control = list(strip_nested_edges.target(layers))
        details.append(strip_ink._local(ink, control))
        actual.extend(document(ink, origin))
        expected.extend(document(control, fixed))
    result["strip_ink"] = details
    if not all(d["match"] for d in details):
        result["status"] = "failed"
    return panel_ink.finish(result, expected, actual, streams)
