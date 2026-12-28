"""Check panel-specific payloads in addition to the two image digests."""
from . import panel_content_evidence as content, panel_host_evidence as hosts
from . import panel_scroll_evidence as scroll, panel_run_evidence


def runs(case, passed, digest_pair):
    ink = case.get("runs_ink")
    return (digest_pair(ink, passed) and ink.get("glyph_runs") and ink.get("control_glyph_runs") and
            (not passed or ink["glyph_runs"] == case.get("actual") == case.get("expected") ==
             ink["control_glyph_runs"]))


def _replaced(panel, source):
    items = source.get("items")
    if not isinstance(items, list) or not items or not all(isinstance(i, dict) for i in items):
        return False
    draws = panel.get("draws")
    if not (isinstance(draws, list) and draws):
        return False
    for key, name in (("resource", "images"), ("label", "glyph_runs")):
        values = panel.get(name)
        if not isinstance(values, list) or len(values) != sum(key in i for i in items):
            return False
    return [d for d in draws if isinstance(d, dict) and d.get("kind") == "image"] == panel["images"]


def complete(case, mode, panels):
    if mode in ("scroll_text", "line_runs", "sizing"):
        return panel_run_evidence.complete(case, mode, panels)
    if mode not in ("label_flow", "replaced", "classic", "baselines", "basis", "generated",
                    "forms", "floats", "scroll_fixed", "scroll_matrix", "overflow"):
        return True
    source = (case.get("surface") or {}).get(mode)
    if not isinstance(source, list) or len(source) != len(panels):
        return False
    if mode in ("floats", "forms", "scroll_fixed"):
        return hosts.complete(case, mode, panels, source)
    if mode in ("scroll_matrix", "overflow"):
        verify = scroll.matrix if mode == "scroll_matrix" else scroll.overflow
        return all(verify(*row) for row in zip(panels, source, case[mode+"_controls"], strict=True))
    if mode in ("basis", "generated"):
        return content.generated(case, panels, source) if mode == "generated" else all(
            content.basis(*row) for row in zip(panels, source, case["basis_controls"], strict=True))
    if mode == "classic":
        return all(content.classic(p, s) for p, s in zip(panels, source, strict=True))
    if not all(isinstance(s, dict) for s in source): return False
    if mode == "replaced":
        return all(_replaced(p, s) for p, s in zip(panels, source, strict=True))
    steps = 1 + len(case.get("during", [])) if "before" in case else 0
    fields = ("glyph_runs", "control_glyph_runs", "rectangles", "control_rectangles")
    return all((mode == "baselines" or p.get("relayout_steps") == steps)
               and all(isinstance(p.get(k), list) for k in fields)
               and (p["rectangles"] or p["glyph_runs"]) and (p["control_rectangles"] or p["control_glyph_runs"])
               for p in panels)
