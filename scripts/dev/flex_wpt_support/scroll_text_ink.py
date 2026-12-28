"""Compare actual retained paint and independently placed text without weakening geometry."""
from . import protocol, scroll_text_ink_control
from .scroll_text_ink_stream import Panel


def _pair(a, b, viewport, steps, clips):
    left, right = a.render(viewport), b.render(viewport)
    ok = left["sha256"] == right["sha256"] and a.clips == clips
    return dict(viewport=viewport, match=ok, relayout_steps=steps,
                actual_sha256=left["sha256"], control_sha256=right["sha256"],
                rectangles=left["rectangles"], control_rectangles=right["rectangles"],
                glyph_runs=a.words, control_glyph_runs=b.words, clips=a.clips, control_clips=b.clips,
                visible=left["glyph_runs"], control_visible=right["glyph_runs"])


def compare(case, results, compare_boxes):
    boxes, kind = case["boxes"], case["comparison"]
    layouts = [protocol.rectangles(b, value) for b, (_, value) in zip(boxes, results[:len(boxes)], strict=True)]
    verdict = compare_boxes(case, layouts)
    groups = case["surface"]["scroll_text"]
    values = iter(raw for _, raw in results[len(boxes):])
    drawings = iter([next(values, "") for group in groups for _ in group])
    ink = []
    for i, (group, target) in enumerate(zip(groups, case["scroll_text_controls"], strict=True)):
        a, b = Panel(), Panel()
        for index, paints in group:
            head, stream = next(drawings).split("|")
            steps, bounds = head.split(" ", 1)
            if int(steps) != int("before" in case) or protocol.rectangles(boxes[index], bounds) != layouts[index]:
                raise ValueError("scroll paint changed layout or mutation count")
            panel = b if kind == "scroll-clipped-labels" and index else a
            panel.read(stream, paints)
        if kind == "scroll-clipped-labels":
            viewport = case["expected"]
            clips = [viewport] * len(case["labels"])
            pair = _pair(a, b, viewport, int(steps), clips)
            last = layouts[1][-1]
            full = [0, 0, viewport[2], last[1]+last[3]]
            left, right = a.render(full, uncut=True), b.render(full, uncut=True)
            pair.update(full_sha256=left["sha256"], control_full_sha256=right["sha256"])
            pair["match"] &= (left["sha256"] == right["sha256"] and b.clips == clips and
                              a.words == b.words == case["labels"] and 0 < len(pair["visible"]) < len(a.words))
        else:
            frames = verdict["control"] if kind == "scroll-shrink-fixed" else case["expected"]
            if kind == "scroll-fixed-controls":
                frames = frames[i]
            scroll_text_ink_control.compose(kind, b, target, frames, values)
            zero = kind == "scroll-zero-width"
            viewport = frames if zero else frames[0]
            pair = _pair(a, b, viewport, int(steps), [[0]*4] if zero else b.clips)
        ink.append(pair)
    if next(values, None) is not None:
        raise ValueError("extra scroll label reply")
    verdict["scroll_text_ink"] = ink
    if not ink or not all(pair["match"] for pair in ink):
        verdict.update(status="failed", reason="scroll label coverage differs")
    return verdict
