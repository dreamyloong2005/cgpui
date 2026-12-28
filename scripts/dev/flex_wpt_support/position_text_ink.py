"""Keep original geometry and scroll assertions in addition to native pixels."""
from . import floats_ink_viewport, position_history_ink, position_pixels
from . import position_text_control, position_text_viewport, protocol


def compare(case, results):
    mode = case["comparison"]
    box, *others = case["boxes"]
    (_, first), *rest = results
    if mode == "positioned-scroll-reflow":
        geometry, metrics, stream = first.split("|")
    else:
        geometry, stream = first.split("|")
    frames = [protocol.rectangles(box, geometry)]
    frames.extend(protocol.rectangles(b, raw) for b, (_, raw) in zip(others, rest[:len(others)], strict=True))
    result = position_pixels.compare(case, frames)
    probes = [value for _, value in rest[len(others):]]
    if mode == "positioned-scroll-reflow":
        if probes or "before" not in case:
            raise ValueError("invalid positioned scroll replay")
        ink = position_history_ink.compare(case, metrics, stream)
    elif mode == "empty-positioned-viewport":
        if probes or case["expected"] or case["position_controls"]:
            raise ValueError("not an empty viewport")
        ink = floats_ink_viewport.capture(stream, case["position_items"], frames[0])
    else:
        control, paints = position_text_control.paint(case, probes)
        ink = position_text_viewport.pair(stream, case["position_items"], paints, control,
                                          mode == "legacy-vertical-label")
    result["position_ink"] = ink
    if not ink["match"] or ink.get("metrics_match") is False:
        result.update(status="failed", reason="positioned content or scrollport paint differs")
    return result
