"""Require the old edge gate and a complete paint comparison in every panel."""
from math import isfinite

from . import flow_figure_draws, min_item_ink, protocol, replaced_ink_control as controls, symbol_ink, visual_pixels


def _render(view, spans, glyph, panel):
    rows = [" ".join(map(str, ["R", *rect, *rgb.to_bytes(3, "big")])) for *rect, rgb in spans]
    labels = [item["label"] for item in panel["items"] if "label" in item]
    if glyph:
        n, line = glyph.split(maxsplit=1)
        if n != "1" or not line.startswith("G "):
            raise ValueError("missing native anonymous text")
        rows.append(line)
    stream = " ".join([str(len(rows)), *rows])
    _, image = visual_pixels.render(view, stream, expanded_strokes=True, text_spaces=True)
    if image["glyph_runs"] != labels:
        raise ValueError("different anonymous text")
    return image


def _panel(subject, fixed, expected, frames, drawing, text):
    source = dict(surface=dict(figure=subject["items"]))
    if "under" in subject:
        source["backdrop"] = subject["under"]
    if "clip" in subject:
        draws, images, native = min_item_ink.observe(subject, frames, drawing)
    else:
        draws, images, native = flow_figure_draws.observe(source, frames, drawing, snap=controls.snap)
    control = list(controls.rectangles(fixed, expected))
    observed = probe = None
    if text:
        metrics, observed, probe = text
        em, height, baseline = map(float, metrics.split())
        label, = [item for item in fixed["items"] if "label" in item]
        if (not all(isfinite(v) for v in (em, height, baseline)) or min(height, em) <= 0 or
                label["em"] not in (None, em) or label["line_height"] not in (None, height)):
            raise ValueError("different control font or line height")
    view = [0, 0, max(x+w for x, y, w, h, _ in native+control), max(y+h for x, y, w, h, _ in native+control)]
    a = _render(view, native, observed, subject)
    b = _render(view, control, probe, fixed)
    return dict(actual_sha256=a["sha256"], control_sha256=b["sha256"], match=a["sha256"] == b["sha256"],
                draws=draws, images=images, glyph_runs=a["glyph_runs"], viewport=view)


def compare(case, results, compare_boxes):
    if case["comparison"] == "replaced-icon-viewports":
        return symbol_ink.compare(case, results, compare_boxes)
    frames, diagrams = [], []
    for box, (_, raw) in zip(case["boxes"], results, strict=True):
        layout, drawing, *text = raw.split("|")
        if case["comparison"] == "snapped-item-edges":
            steps, layout = layout.split(" ", 1)
            if steps != "0" or text:
                raise ValueError("invalid static minimum item")
        frames.append(protocol.rectangles(box, layout))
        diagrams.append((drawing, text))
    result = compare_boxes(case, frames)
    panels = [_panel(test, control, expected, actual, *stream)
              for test, control, expected, actual, stream in zip(case["surface"]["replaced"],
                  case["replaced_controls"], case["expected"], frames, diagrams, strict=True)]
    if not panels or not all(panel["match"] for panel in panels):
        result.update(status="failed", reason="replaced panel paint mismatch")
    return dict(result, replaced_ink=panels)
