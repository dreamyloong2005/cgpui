"""Check stream make-up, not just hash equality, for content and history panels."""
import re


def _digest(value):
    return isinstance(value, str) and bool(re.fullmatch("[0-9a-f]{64}", value))


def complete(case, ink, passed):
    mode = case.get("comparison")
    if mode == "positioned-scroll-reflow":
        return (ink.get("relayout_steps") == 1 and ink.get("theme") == "overlay-8px" and
                all(isinstance(ink.get(k), list) and len(ink[k]) == 2
                    for k in ("client", "scroll", "initial_range", "final_range", "control_rectangles")) and
                isinstance(ink.get("rectangles"), list) and len(ink["rectangles"]) >= 2 and
                (not passed or ink.get("metrics_match") is True and ink["initial_range"] == [0, 0] and
                 ink["final_range"][0] == 0 and isinstance(ink["final_range"][1], (float, int)) and
                 ink["final_range"][1] > 0 and len(ink["rectangles"]) == 2))
    if mode not in ("legacy-vertical-label", "positioned-label-strip", "empty-positioned-viewport"):
        return True
    items = case.get("position_items")
    if not items or not isinstance(items, list) or not all(
            isinstance(i, dict) and isinstance(i.get("text", ""), str) for i in items):
        return False
    runs = [w for i in items for w in i.get("text", "").split()]
    if mode == "empty-positioned-viewport":
        return bool(runs and ink.get("glyph_runs") == runs and ink.get("rectangles") and
                    _digest(ink.get("unclipped_sha256")) and type(ink.get("visible_pixels")) is int and
                    ink.get("viewport") == [0, 0, 800, 600] and (not passed or ink["visible_pixels"] == 0))
    if not (runs and ink.get("source_runs") == runs and _digest(ink.get("stream_sha256")) and
            ink.get("control_frames") and ink.get("glyph_runs") and ink.get("control_glyph_runs")):
        return False
    if mode == "legacy-vertical-label":
        return ink["glyph_runs"] == ink["control_glyph_runs"] == runs
    return bool(ink.get("rectangles") and ink.get("control_rectangles") and
                (not passed or ink["glyph_runs"] == ink["control_glyph_runs"] and
                 len(ink["glyph_runs"]) == len(runs)-1))
