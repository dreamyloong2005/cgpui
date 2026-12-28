"""Require the visible stream, clipped runs and both complete masks for long scrollers."""
from .panel_evidence import digest_pair
from .panel_scroll_evidence import _vector


def complete(panel, source, target, kind):
    if (not isinstance(source, list) or not source or not isinstance(target, list) or not target or
            any(not isinstance(pair, list) or len(pair) != 2 or not isinstance(pair[1], list) for pair in source)):
        return False
    items = source[0][1] if kind == "scroll-clipped-labels" else [i for _, group in source for i in group]
    if not all(isinstance(i, dict) for i in items + target):
        return False
    for group, prefix in ((items, ""), (target, "control_")):
        words = [i["text"] for i in group if "text" in i]
        clips, visible = panel.get(prefix+"clips"), panel.get(prefix+"visible")
        if (panel[prefix+"glyph_runs"] != words or not isinstance(clips, list) or len(clips) != len(words)
                or any(c is not None and (not _vector(c, 4) or min(c) < 0) for c in clips)
                or not isinstance(visible, list) or visible != words[:len(visible)]):
            return False
    if panel.get("relayout_steps") != int(kind == "scroll-zero-width"):
        return False
    if kind == "scroll-clipped-labels":
        return (0 < len(panel["visible"]) < len(panel["glyph_runs"]) and digest_pair(dict(
            actual_sha256=panel.get("full_sha256"), control_sha256=panel.get("control_full_sha256"),
            match=panel["match"]), panel["match"]) and panel["control_clips"] == [panel["viewport"]]*len(words))
    if kind == "scroll-zero-width":
        return panel["clips"] == [[0]*4] and not panel["visible"] and not words
    return bool(words) and panel["visible"] == panel["control_visible"] == words
