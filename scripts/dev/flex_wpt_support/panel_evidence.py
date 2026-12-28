"""Only complete pairs of independently rendered surfaces count as panel evidence."""
import re

from . import panel_flow_evidence as flows, panel_series_evidence as series, stack_ink_evidence


def digest_pair(item, passed):
    if not isinstance(item, dict):
        return False
    a, b = item.get("actual_sha256"), item.get("control_sha256")
    return (all(isinstance(s, str) and re.fullmatch("[0-9a-f]{64}", s) for s in (a, b))
            and (not passed or a == b and item.get("match", item.get("status") == "passed") is True))


def _observed(c, key, passed):
    panels, controls = c.get(key + "_ink"), c.get(key + "_controls")
    if not (isinstance(panels, list) and panels and isinstance(controls, list)
            and len(panels) == len(controls) and all(digest_pair(v, passed) for v in panels)):
        return False
    if key == "writing":
        return all(digest_pair(v.get(layer), passed) for v in panels for layer in ("boxes", "ahem"))
    return series.complete(c, key, panels)


def panel_method(c, passed):
    if c.get("kind") == "stack" and c.get("mode") in ("labels", "list", "clip"):
        return "native-panel" if stack_ink_evidence.complete(c, passed, digest_pair) else "non-pixel"
    if c.get("kind") == "runs":
        return "native-panel" if series.runs(c, passed, digest_pair) else "non-pixel"
    if "document_ink" in c or "strip_controls" in c:
        if not all(digest_pair(c.get(k), passed) for k in ("document_ink", "viewport_ink")):
            return "non-pixel"
        if "strip_controls" in c and not _observed(c, "strip", passed):
            return "non-pixel"
        return "native-document"
    for mode, key in (("paired", "pair_ink"), ("table", "table_ink")):
        if key in c or mode in (c.get("surface") or {}):
            return "native-panel" if flows.paired(c, key, passed, digest_pair) else "non-pixel"
    for mode, valid in (("figure", flows.figure), ("document_item", flows.document_item)):
        if mode + "_ink" in c or mode in (c.get("surface") or {}):
            ink = c.get(mode + "_ink")
            return "native-panel" if digest_pair(ink, passed) and valid(c, ink) else "non-pixel"
    for key in ("row", "tile", "self", "writing", "label_flow", "replaced", "classic", "baselines",
                "basis", "generated", "scroll_fixed", "floats", "forms", "overflow", "scroll_matrix",
                "scroll_text", "line_runs", "sizing"):
        if key + "_ink" in c or key + "_controls" in c or key in (c.get("surface") or {}):
            return "native-panel" if _observed(c, key, passed) else "non-pixel"
    return None
