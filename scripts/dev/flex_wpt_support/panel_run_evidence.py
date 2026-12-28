"""Validate paired line and item paint; never accept digests alone."""
from .panel_scroll_evidence import _vector


def complete(case, mode, panels):
    sources = (case.get("surface") or {}).get(mode)
    if not isinstance(sources, list) or len(sources) != len(panels):
        return False
    for panel, source, target in zip(panels, sources, case[mode + "_controls"], strict=True):
        if not source or not target or not _vector(panel.get("viewport"), 4) or min(panel["viewport"][2:]) <= 0:
            return False
        for prefix in ("", "control_"):
            keys = ["rectangles", "glyph_runs"]
            if mode == "sizing":
                keys.extend(["rings", "ahem"])
            if not all(isinstance(panel.get(prefix + key), list) for key in keys):
                return False
            words = panel[prefix + "glyph_runs"]
            if not all(isinstance(word, str) and word for word in words):
                return False
            if not any(panel[prefix + key] for key in keys) or (mode == "line_runs" and not words):
                return False
        if mode == "scroll_text":
            from .scroll_text_ink_evidence import complete as validate
            if not validate(panel, source, target, case["comparison"]):
                return False
    return True
