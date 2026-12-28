"""Strict comparison for native alignment samples with visible overflow."""
import math

from . import lanes_series, protocol


def _trace(data, width, height):
    fields, i, positions, spill = data.split(), 0, [], []
    while i < len(fields):
        glyph = fields[i] == "G"
        count = int(fields[i+2]) if glyph else 1
        if not 1 <= count <= 256:
            raise ValueError("bad alignment trace")
        if glyph:
            i += 3
        for _ in range(count):
            x, y, w, h = map(float, fields[i:i+4])
            if not all(map(math.isfinite, (x, y, w, h))) or min(w, h) < 0:
                raise ValueError("invalid alignment command bounds")
            positions.append((i, x, y))
            end = i + (8 if glyph else 7)
            if min(x, y) < 0 or x+w > width or y+h > height:
                spill.append(fields[i:end])
            i = end
    if i != len(fields) or not positions:
        raise ValueError("incomplete alignment frame")
    return fields, positions, spill


def _translate(trace, dx, dy):
    fields, positions, _ = trace
    for i, x, y in positions:
        fields[i:i+2] = [str(x+dx), str(y+dy)]
    data = " ".join(fields)
    if not lanes_series._contained(data, 600):
        raise ValueError("translated alignment frame exceeds viewport")
    return data


def compare(case, value, references, compare_paint):
    if case.get("reverse_labels") or case.get("exact_label_frame"):
        # Nonintegral heights and orthogonal text can span two frames.
        # Compare every unrounded fill and glyph command, including
        # overflow, permitting only disjoint drawing operations to commute.
        from . import lanes_visual_paint
        return lanes_visual_paint.compare(case, value, references)
    target = case.get("reference_case")
    if (not target or len(references) != 1 or references[0][0] != "ok" or
            protocol.request(0, target) == protocol.request(0, case)):
        return dict(status="failed", error="missing independent alignment frame")
    try:
        size, left = lanes_series._frame(value)
        other, right = lanes_series._frame(references[0][1])
        if size != other:
            return dict(status="failed", error="different alignment frames", actual=size, expected=other)
        if not size[1].is_integer() or size[0] > 800 or size[1] > 600:
            return dict(status="unsupported", reason="fractional or oversized alignment frame")
        for request in (case, target):
            context = request["context"]
            if "width" in context and context["width"] + sum(
                    context.get(edge+"_"+side, 0) for edge in ("padding", "border")
                    for side in ("left", "right")) != size[0]:
                return dict(status="failed", error="incorrect alignment frame width")
        a, b = _trace(left, *size), _trace(right, *size)
        # Paint outside a sample can touch another sample or a caption.
        # Require identical, ordered commands there, including glyph masks.
        if a[2] != b[2]:
            return dict(status="failed", error="different alignment overflow paint")
        if "alignment_origin" in case:
            if tuple(case["alignment_size"]) != size:
                return dict(status="failed", error="incorrect padded frame dimensions")
            dx, dy = case["alignment_origin"]
        else:
            dx, dy = (math.ceil(max(0, -min(t[k] for t in a[1]+b[1]))) for k in (1, 2))
        clean = {k: v for k, v in case.items() if k != "alignment_frame"}
        clean.update(property="", reference_case=target | {"property": ""})
        return compare_paint(clean, _translate(a, dx, dy), [("ok", _translate(b, dx, dy))]) | {
            "frame_size": size, "reference_size": other, "overflow_commands": len(a[2])}
    except (ValueError, IndexError, OverflowError) as error:
        return dict(status="failed", error=f"invalid alignment frame: {error}")
