"""Compare retained scrollbar paint against the explicit CSS scroll/br control."""
from math import isfinite

from . import visual_pixels


def compare(case, metrics, stream):
    initial_x, initial_y, w, h, sw, sh, dx, dy = values = list(map(float, metrics.split()))
    if not all(map(isfinite, values)) or min(w, h, sw, sh) <= 0:
        raise ValueError("invalid scrollport metrics")
    # The reference has overflow-x:hidden and overflow-y:scroll, with
    # one UA normal line per explicit br. Use the same 8px overlay theme.
    width, height, breaks = case["expected"]
    content = max(height, breaks * 19.2)
    track = f"R {width-8} 0 8 {height} 240 240 240"
    thumb = f"R {width-8} 0 8 {height*height/content} 128 128 128"
    view = [0, 0, width, height]
    actual, a = visual_pixels.render(view, stream)
    target, b = visual_pixels.render(view, f"2 {track} {thumb}")
    ok = (initial_x == initial_y == dx == 0 and dy > 0 and w == width == sw and h == height and
          abs(sh-content) < .001 and abs(dy-(content-height)) < .001)
    return dict(actual_sha256=a["sha256"], control_sha256=b["sha256"], match=actual == target,
                viewport=view, rectangles=a["rectangles"], control_rectangles=b["rectangles"],
                initial_range=[initial_x, initial_y], final_range=[dx, dy], client=[w, h], scroll=[sw, sh],
                metrics_match=ok, relayout_steps=1, theme="overlay-8px")
