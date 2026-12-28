"""Check live table ink against an independent table, block, span or blank page."""
from hashlib import sha256

from . import protocol, self_ink_stream, table_ink_source, table_ink_stream, visual_pixels


def _render(commands, blank):
    if commands or not blank:
        return self_ink_stream.image([0, 0, 800, 1024], commands)
    # A verified empty control (or a complete stream clipped to nothing)
    # has no atlas to sample. Use the same white backing and 8px guard.
    width, height = 816, 1040
    png = visual_pixels._png(width, height, b"\xff" * (width*height*3))
    return png, dict(width=width, height=height, padding=8, glyph_runs=[], rectangles=[],
                     sha256=sha256(png).hexdigest())


def _paint(page, raw, blank=False):
    boxes, layers, before = page
    parts = raw.split("|")
    if len(parts) != len(boxes)*2+1 or parts[-1] or not boxes:
        raise ValueError("missing native table root")
    frames, commands, roots = [], [], []
    for box, layer, layout, stream in zip(boxes, layers, parts[::2][:-1], parts[1::2], strict=True):
        steps, bounds = layout.split(" ", 1)
        if int(steps) != len(before):
            raise ValueError("lost table relayout")
        current = protocol.rectangles(box, bounds)
        pixels, info = table_ink_stream.decode(stream, layer["ink"], current)
        frames.append(current)
        roots.append(dict(info, steps=int(steps)))
        commands.extend(pixels)
    image, report = _render(commands, blank)
    return frames, image, dict(report, roots=roots)


def compare(case, results, compare_boxes):
    subject, other, probes = table_ink_source.pages(case)
    blank = case.get("reference") == "/css/reference/blank.html"
    if not results or len(results) != 1 + bool(other[0]) + len(probes):
        raise ValueError("wrong table answer count")
    frames, pixels, report = _paint(subject, results[0][1], blank)
    if other[0]:
        fixed, target, control = _paint(other, results[1][1])
        frames.extend(fixed)
    elif blank or "spanning" in case:
        # Spanning references use independent fixed tracks and empty blocks;
        # no control dimensions or colors enter the native subject query.
        commands = list(self_ink_stream._rectangles(case["expected"], 0, 0))
        target, control = _render(commands, blank)
    else:
        raise ValueError("missing table control")
    measures = [protocol.rectangles(b, raw) for b, (_, raw) in
                zip(probes, results[1+bool(other[0]):], strict=True)]
    result = compare_boxes(case, frames + measures)
    result["table_ink"] = dict(subject=report, control=control, match=pixels == target,
                               actual_sha256=report["sha256"], control_sha256=control["sha256"],
                               relayout_steps=report["roots"][0]["steps"], probes=measures, bounds=frames)
    if pixels != target:
        result.update(status="failed", reason="different table paint")
    return result
