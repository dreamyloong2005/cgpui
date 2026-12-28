"""Evidence for scrolling, float and widget hosts, including offscreen drawings."""
from .panel_flow_evidence import _digest


def _draws(records):
    return isinstance(records, list) and bool(records)


def scroll_fixed(panel, items):
    return (_draws(items) and _draws(panel.get("viewport")) and len(panel["viewport"]) == 4 and
            all(_draws(panel.get(k)) and all(isinstance(r, list) and len(r) == 5 for r in panel[k])
                for k in ("rectangles", "control_rectangles")) and
            type(panel.get("differing_pixels")) is int and panel["differing_pixels"] >= 0 and
            panel.get("match") == (panel["differing_pixels"] == 0))


def floats(panel, items, blank):
    if not (_draws(items) and all(isinstance(i, dict) and isinstance(i.get("text", ""), str) for i in items) and
            _draws(panel.get("rectangles")) and _draws(panel.get("viewport")) and len(panel["viewport"]) == 4):
        return False
    if panel.get("glyph_runs") != [w for i in items for w in i.get("text", "").split()]:
        return False
    if blank:
        return (panel["viewport"] == [0, 0, 800, 600] and panel["glyph_runs"] and
                _digest(panel.get("unclipped_sha256")) and type(panel.get("visible_pixels")) is int and
                panel["visible_pixels"] >= 0 and panel.get("match") == (panel["visible_pixels"] == 0) and
                panel.get("control_rectangles") == [] and panel.get("control_glyph_runs") == [])
    return _draws(panel.get("control_rectangles")) and panel.get("control_glyph_runs") == panel["glyph_runs"]


def forms(panel, items, control):
    for side, key, plan in (("subject", "actual_sha256", items), ("control", "control_sha256", control)):
        view = panel.get(side)
        if not (isinstance(view, dict) and view.get("sha256") == panel[key] and
                all(type(view.get(k)) is int and view[k] > 0 for k in ("width", "height")) and
                all(isinstance(view.get(k), list) for k in ("rectangles", "glyph_runs", "widgets")) and
                isinstance(plan, dict) and _draws(view["widgets"]) and view["widgets"] == plan.get("widgets") and
                view["glyph_runs"] == plan.get("labels", []) and (view["rectangles"] or view["glyph_runs"])):
            return False
    return bool(items)


def complete(case, mode, panels, source):
    if mode == "floats":
        return all(floats(p, s, case.get("comparison") == "float-viewport")
                   for p, s in zip(panels, source, strict=True))
    if mode == "forms":
        return all(forms(*row) for row in zip(panels, source, case["forms_controls"], strict=True))
    return mode == "scroll_fixed" and all(
        scroll_fixed(p, s) and p.get("relayout_steps") == int("before" in case)
        for p, s in zip(panels, source, strict=True))
