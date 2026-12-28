"""Compare real tile paint and independently placed controls panel by panel."""
from . import protocol, tile_ink_control, visual_pixels


def compare(case, results, compare_boxes):
    frames, details = [], []
    n = len(case["boxes"])
    probes = iter(value for _, value in results[n:])
    wrap = case["surface"].get("wrap", False)
    for box, (_, data), keys, target, shell in zip(case["boxes"], results[:n], case["identities"],
                                                  case["tile_controls"], case["surface"]["tiles"], strict=True):
        layout, stream = data.split("|")
        frames.append(protocol.rectangles(box, layout))
        digits = [key[0] for key in keys if key[0]]
        control = tile_ink_control.stream(target, {key: next(probes, "") for key in digits}, patterns=wrap)
        if wrap:
            from . import wrap_ink
            viewport = wrap_ink.extent(frames[-1], target)
            actual, a = wrap_ink.render(viewport, stream, shell, keys)
            expected, b = wrap_ink.render(viewport, control, target["host"], [k for k, _ in target["items"]])
        else:
            viewport = target["outer"]
            actual, a = visual_pixels.render(viewport, stream)
            expected, b = visual_pixels.render(viewport, control)
        if a["glyph_runs"] != digits or sorted(b["glyph_runs"]) != sorted(digits):
            raise ValueError("incorrect tile glyph sequence")
        details.append(dict(actual_sha256=a["sha256"], control_sha256=b["sha256"],
                            glyph_runs=digits, viewport=viewport, match=actual == expected))
    if next(probes, None) is not None or not details:
        raise ValueError("unexpected tile probes")
    result = compare_boxes(case, frames)
    result["tile_ink"] = details
    if not all(item["match"] for item in details):
        result.update(status="failed", reason="tile paint mismatch")
    return result
