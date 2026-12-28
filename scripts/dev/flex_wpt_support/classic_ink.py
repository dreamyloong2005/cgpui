"""Apply native tree paint and reference ink in addition to the strict geometry comparison."""
from . import classic_ink_control, protocol, self_ink_stream, visual_pixels


def _actual(background, foreground, words):
    count, fills = background.split(maxsplit=1)
    tokens = iter(foreground.split())
    n = int(next(tokens, ""))
    if n != len(words):
        raise ValueError("missing classic label paints")
    stream = [str(int(count) + n), fills]
    for _, clip in words:
        if next(tokens, "") != str(int(clip)) or next(tokens, "") != "G":
            raise ValueError("wrong native label clip or command")
        stream.append(self_ink_stream._glyph(tokens, 0, 0))
    if next(tokens, None) is not None:
        raise ValueError("extra native label data")
    return " ".join(stream)


def compare(case, results, compare_boxes):
    tree, *measures = case["boxes"]
    bounds, background, foreground = results[0][1].split("|")
    position = 1 + len(measures)
    frames = [protocol.rectangles(tree, bounds)]
    frames.extend(protocol.rectangles(b, raw) for b, (_, raw) in zip(measures, results[1:position], strict=True))
    result = compare_boxes(case, frames)
    probes = iter(raw for _, raw in results[position:])
    source, = case["surface"]["classic"]
    words = [(w, item.get("clip", False)) for item in source for w in item.get("text", "").split()]
    viewport = [0, 0, *(max(a, b) for a, b in zip(frames[0][0][2:], result["control"][0][2:], strict=True))]
    actual, a = visual_pixels.render(viewport, _actual(background, foreground, words))
    target, b = self_ink_stream.image(viewport, classic_ink_control.paint(case, result["control"], probes))
    if next(probes, None) is not None or a["glyph_runs"] != [w for w, _ in words] or b["glyph_runs"] != a["glyph_runs"]:
        raise ValueError("wrong classic word or isolated probe count")
    result["classic_ink"] = [dict(actual_sha256=a["sha256"], control_sha256=b["sha256"], match=actual == target,
                                  viewport=viewport, rectangles=a["rectangles"], control_rectangles=b["rectangles"],
                                  glyph_runs=a["glyph_runs"], clipped=sum(clip for _, clip in words))]
    if actual != target:
        result.update(status="failed", reason="classic panel paint mismatch")
    return result
