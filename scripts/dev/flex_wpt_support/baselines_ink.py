"""Compare native inline paint and the reference's independently aligned runs."""
from . import baselines_ink_control, panel_surface, protocol, self_ink_stream, self_ink_strokes, visual_pixels


def _actual(panel, stream):
    # Native solid strokes describe the actual border shape. Apply the same
    # dotted pattern policy to that shape and to the authored reference.
    tokens = iter(stream.split())
    count = int(next(tokens, ""))
    if count != 1 + int(panel["edge"] >= 0) + sum(panel["visible"]) or count > 16:
        raise ValueError("invalid inline paint count")
    for i in range(count):
        tag = next(tokens, "")
        if i == 0 and tag != "R" or i == 1 and panel["edge"] >= 0 and tag == "G":
            raise ValueError("missing native box paint")
        if tag == "G":
            yield self_ink_stream._glyph(tokens, 0, 0)
            continue
        if tag not in ("R", "B"):
            raise ValueError("unsupported inline paint")
        width = float(next(tokens, "")) if tag == "B" else 0
        x, y, w, h, rgb = visual_pixels._rect(tokens)
        color = int.from_bytes(rgb, "big")
        rect = [x, y, w, h]
        if i == 1 and panel["edge"] >= 0:
            if tag == "B" and width > 0:
                tiles = panel_surface.sides(rect, [width]*4, color, "dotted")
            elif tag == "R" and panel["widths"] == [0, 0, h, 0]:
                tiles = self_ink_strokes.patterned(rect, color, "x")
            else:
                raise ValueError("invalid inline border")
        elif tag == "R":
            tiles = panel_surface.tile(rect, color)
        else:
            raise ValueError("extra inline stroke")
        yield from self_ink_stream._rectangles(tiles, 0, 0)
    if next(tokens, None) is not None:
        raise ValueError("trailing inline commands")


def compare(case, results, compare_boxes):
    source = case["surface"]["baselines"]
    total = len(case["boxes"])
    frames, streams = [], []
    for box, (_, raw) in zip(case["boxes"], results[:total], strict=True):
        if len(frames) < len(source):
            raw, stream = raw.split("|")
            streams.append(stream)
        frames.append(protocol.rectangles(box, raw))
    result = compare_boxes(case, frames)
    probes = iter(value for _, value in results[total:])
    details = []
    for panel, target, positions, stream in zip(source, case["baselines_controls"], result["control"],
                                                streams, strict=True):
        # Capture the complete isolated line, including visible overflow.
        view = [0, 0, 784, 256]
        actual, a = self_ink_stream.image(view, _actual(panel, stream))
        control, b = self_ink_stream.image(view, baselines_ink_control.stream(target, positions, probes))
        if sorted(a["glyph_runs"]) != sorted(b["glyph_runs"]):
            raise ValueError("missing or extra baseline glyphs")
        details.append(dict(actual_sha256=a["sha256"], control_sha256=b["sha256"], match=actual == control,
                            glyph_runs=a["glyph_runs"], rectangles=a["rectangles"], viewport=view,
                            control_glyph_runs=b["glyph_runs"], control_rectangles=b["rectangles"]))
        if actual != control:
            result.update(status="failed", reason="inline baseline paint mismatch")
    if not details or next(probes, None) is not None:
        raise ValueError("invalid baseline probe count")
    return dict(result, baselines_ink=details)
