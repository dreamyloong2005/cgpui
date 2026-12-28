"""Compare entire fixed diagrams, or identical paints at every native border box."""
from math import isfinite

from .reference_pixels import raster


def paint(box, style):
    x, y, width, height = box
    if style["fill"] is not None:
        yield [x, y, width, height, style["fill"]]
    for side, (thickness, kind, color) in style["borders"].items():
        if kind != "solid":
            raise ValueError("non-solid positioned border")
        if side in ("left", "right"):
            left = x if side == "left" else x + width - thickness
            yield [left, y, thickness, height, color]
        else:
            top = y if side == "top" else y + height - thickness
            yield [x, top, width, thickness, color]


def _render(case, results):
    y, ink = 0, list(case.get("backdrop", []))
    for layer, frames in zip(case["layers"], results, strict=True):
        if "outer" in layer and frames[0] != [0, 0, *layer["outer"]]:
            raise ValueError("host float changed size or origin")
        for i in layer["order"]:
            x0, y0, width, height = frames[i]
            rect = [x0 + layer["x"], y0 + y + layer["y"], width, height]
            ink.extend(paint(rect, layer["colors"][i]))
        if "advance" in layer:
            y += layer["advance"]
        else:
            y += frames[0][3] + layer["below"]
    return ink


def _surface(ink, dx, dy):
    return raster([[x + dx, y + dy, w, h, fill] for x, y, w, h, fill in ink])


def compare(case, results):
    try:
        if case["comparison"] == "legacy-vertical-label":
            from .position_legacy import compare as vertical
            return vertical(results)
        if case["comparison"] == "positioned-scroll-reflow":
            from .position_history import compare as reflow
            return reflow(case, results)
        if case["comparison"] in ("positioned-label-strip", "empty-positioned-viewport"):
            from .position_offscreen import compare as offscreen
            return offscreen(case, results)
        if case["comparison"] == "outer-cb-border-boxes":
            ok = bool(results) and results == case["expected"]
            return dict(status="passed" if ok else "failed", actual=results)
        for box, frames in zip(case["boxes"], results, strict=True):
            if len(frames) != 1 + len(box["children"]):
                raise ValueError("incorrect number of positioned boxes")
            if any(len(r) != 4 or not all(map(isfinite, r)) or min(r[2:]) < 0 for r in frames):
                raise ValueError("invalid native positioning result")
        if case["comparison"] == "fixed-control-border-boxes":
            ok = results and results == case["expected"]
            return dict(status="passed" if ok else "failed", actual=results)
        if case["comparison"] != "caption-relative-solid-rgb":
            raise ValueError("unsupported positioning comparison")
        actual = _render(case, results)
        # Preserve negative overflow and border pixels in both trees by using a
        # common translation. Never normalize the two origins independently.
        all_ink = actual + case["expected"]
        dx, dy = (-min([0] + [r[i] for r in all_ink]) for i in (0, 1))
        a, b = _surface(actual, dx, dy), _surface(case["expected"], dx, dy)
        count = 0 if a == b else sum(a[i:i+3] != b[i:i+3] for i in range(0, len(a), 3))
        return dict(status="failed" if count else "passed", differing_pixels=count, actual=actual)
    except (ValueError, IndexError, TypeError, OverflowError) as exc:
        return dict(status="failed", actual=results, reason=str(exc))
