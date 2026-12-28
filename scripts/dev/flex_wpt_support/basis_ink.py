"""Keep the intrinsic border-box gate and independently require the full overflow ink."""
from hashlib import sha256

from . import basis_ink_control, basis_ink_stream, protocol, reference_pixels


def _same(actual, control):
    return len(actual) == len(control) and all(
        basis_ink_stream.near(a["bounds"], b["bounds"]) and
        all(a[k] == v for k, v in b.items() if k != "bounds") for a, b in zip(actual, control, strict=True))


def _panel(subject, frames, ink, target, expected):
    draws, tiles, images, letters = basis_ink_stream.observe(subject, frames, ink)
    plan, canvases, glyphs = basis_ink_control.compose(target, expected)
    native, control = reference_pixels.raster(tiles), reference_pixels.raster(plan)
    matched = native == control and _same(images, canvases) and _same(letters, glyphs)
    return dict(actual_sha256=sha256(native).hexdigest(), control_sha256=sha256(control).hexdigest(),
                match=matched, viewport=[reference_pixels.WIDTH, reference_pixels.HEIGHT],
                draws=draws, images=images, ahem=letters, control_images=canvases, control_ahem=glyphs)


def compare(case, results, compare_boxes):
    frames, streams = [], []
    for box, (_, raw) in zip(case["boxes"], results, strict=True):
        layout, ink = raw.split("|")
        frames.append(protocol.rectangles(box, layout))
        streams.append(ink)
    result = compare_boxes(case, frames)
    panels = [_panel(*args) for args in zip(case["surface"]["basis"], frames, streams, case["basis_controls"],
                                            case["expected"], strict=True)]
    result["basis_ink"] = panels
    if not panels or not all(p["match"] for p in panels):
        result.update(status="failed", reason="different content ink, canvas or Ahem runs")
    return result
