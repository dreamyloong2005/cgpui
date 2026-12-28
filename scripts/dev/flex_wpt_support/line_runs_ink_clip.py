"""Compare both surfaces of the single-line indefinite-height block."""
from math import isfinite

from . import protocol, row_ink_atlas
from .scroll_text_ink_stream import Panel


def _reference(text, control, probes):
    # A normal-flow, unwrapped line. The reference's clip comes from the
    # max-height and its own measured text, never from the Flex panel.
    viewport, (left, top, width, _) = control
    clip = list(map(float, viewport))
    plane = Panel()
    for label, (_, value) in zip(text.split(), probes, strict=True):
        spacing, advance, line, atlas = value.split(maxsplit=3)
        gap, size, height = map(float, (spacing, advance, line))
        if not all(isfinite(n) and n > 0 for n in (gap, size, height)) or left+size > width:
            raise ValueError("unexpected wrapping in the reference block")
        plane.glyph(row_ink_atlas.word(atlas, label, left, top), clip)
        left += size + gap
    return plane


def compare(case, results, compare_boxes):
    root, measure = case["boxes"]
    subject, = case["surface"]["line_runs"]
    target, = case["line_runs_controls"]
    (_, data), (_, raw), *probes = results
    head, commands = data.split("|")
    steps, layout = head.split(" ", 1)
    if steps != "0":
        raise ValueError("unexpected mutation in a static percentage host")
    frames = [protocol.rectangles(root, layout), protocol.rectangles(measure, raw)]
    result = compare_boxes(case, frames)
    actual = Panel()
    actual.read(commands, [dict(text=w, fill=-1) for w in subject["text"].split()])
    reference = _reference(target["text"], result["control"], probes)
    view, full = result["control"]
    # Preserve full glyph coverage in addition to the native device clip.
    # Render both states at the same size to prove some ink was clipped.
    a, b = actual.render(full), reference.render(full)
    uncut = actual.render(full, uncut=True)
    fixed = reference.render(full, uncut=True)
    matched = (actual.words == reference.words and actual.clips == reference.clips and
               a["sha256"] == b["sha256"] and uncut["sha256"] == fixed["sha256"] != b["sha256"])
    result["line_runs_ink"] = [dict(viewport=view, full_viewport=full, match=matched,
        actual_sha256=a["sha256"], control_sha256=b["sha256"],
        full_sha256=uncut["sha256"], control_full_sha256=fixed["sha256"],
        glyph_runs=actual.words, control_glyph_runs=reference.words,
        visible=a["glyph_runs"], control_visible=b["glyph_runs"],
        rectangles=a["rectangles"], control_rectangles=b["rectangles"],
        clips=actual.clips, control_clips=reference.clips)]
    if not matched:
        result.update(status="failed", reason="different indefinite-height text masks or clip")
    return result
