"""Self-alignment geometry and independent reference-vs-PaintList pixels."""
from . import protocol, self_ink_stream as ink, self_ink_text


def _words(items, frames, probes, metrics):
    for j, item in enumerate(items):
        if "text" not in item:
            continue
        baseline = metrics[j-1][0] if "raise" in item else None
        yield from self_ink_text.labels(item, frames[item.get("index", 0)], probes, baseline)


def compare(case, results, compare_boxes):
    source = case["surface"]["self"]
    n, total = len(source), len(case["boxes"])
    frames, streams = [], []
    for box, (_, raw) in zip(case["boxes"], results[:total], strict=True):
        if len(frames) < n:
            raw, stream = raw.split("|")
            streams.append(stream)
        frames.append(protocol.rectangles(box, raw))
    result = compare_boxes(case, frames)
    probes = iter(value for _, value in results[total:])
    metrics = iter(result["probes"])
    details = []
    for actual, control, items, labels, stream in zip(frames[:n], result["control"], source,
                                                     case["self_controls"], streams, strict=True):
        view, offset = ink.plane(actual+control)
        a, info = ink.image(view, ink.actual(stream, items, *offset))
        sizes = [next(metrics, None) for cell in labels if "text" in cell] if case.get("inline_offsets") else []
        words = _words(labels, control, probes, sizes)
        b, ref = ink.image(view, ink.reference(labels, control, words, *offset))
        text = [w for item in items for w in item.get("text", "").replace("\0", " ").split()]
        if not text or info["glyph_runs"] != text or ref["glyph_runs"] != text:
            raise ValueError("incomplete alignment glyphs")
        details.append(dict(actual_sha256=info["sha256"], control_sha256=ref["sha256"],
                            glyph_runs=text, viewport=view, origin=offset, match=a == b))
        if a != b:
            result.update(status="failed", reason="self-alignment paint mismatch")
    if not details or next(probes, None) is not None:
        raise ValueError("invalid word probe count")
    result["self_ink"] = details
    return result
