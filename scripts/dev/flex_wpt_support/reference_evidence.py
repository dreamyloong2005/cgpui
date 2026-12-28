"""Classify observed reference comparisons separately from adapter verdicts."""
from collections import Counter, defaultdict
from .panel_evidence import digest_pair, panel_method

NATIVE = {"native-paint", "native-image", "native-page", "native-panel", "native-document"}


def _pages(check):
    n, pages = check.get("pages"), check.get("actual") or []
    if not n or n != len(pages):
        return False
    if check.get("comparison") == "nonblank-image-pages":
        return n == 1 and {"bounds", "clip", "nonwhite_pixels"} <= pages[0].keys()
    draws = check.get("draws", [])
    return (check.get("comparison") == "all-page-solid-rgb" and len(draws) == n and
            all({"bounds", "clip", "rgb"} <= d.keys() for d in draws))


def _observation(ink, passed):
    diff = ink.get("differing_pixels")
    return type(diff) is int and diff >= 0 and (not passed or ink.get("status") == "passed")


def _method(c):
    kind, mode = c.get("kind"), c.get("comparison")
    passed = c["status"] == "passed"
    if kind == "print":
        return "native-page" if _pages(c) else "non-pixel"
    if kind == "scroll" and c.get("paint_scroll"):
        from . import scroll_overlay_ink
        ink = c.get("scroll_ink")
        valid = digest_pair(ink, passed) and scroll_overlay_ink.complete(c, ink, passed)
        return "native-paint" if valid else "non-pixel"
    if kind == "position" and c.get("paint_position"):
        from . import position_text_evidence
        ink = c.get("position_ink")
        valid = digest_pair(ink, passed) and position_text_evidence.complete(c, ink, passed)
        return "native-paint" if valid else "non-pixel"
    if kind == "gap" and "gap_ink" in c:
        return "native-panel" if digest_pair(c["gap_ink"], passed) else "non-pixel"
    if c.get("diagram") or c.get("paint_flows"):
        draw = c.get("diagram_ink" if c.get("diagram") else "flows_ink", {})
        draws = draw.get("draws")
        if (_observation(c, passed) and _observation(draw, passed) and isinstance(draw.get("actual"), list)
                and draws and len(draws) == len(c.get("boxes", [])) and all(isinstance(d, list) for d in draws)):
            return "native-paint"
        return "non-pixel"
    if method := panel_method(c, passed):
        return method
    if not _observation(c, passed) or not isinstance(c.get("actual"), list):
        return "non-pixel"
    if kind == "paint" and mode in ("native-image-paint-list-rgb", "native-relayout-paint-list-rgb",
                                    "native-border-paint-list-rgb", "native-gradient-paint-list-rgb"):
        if not _observation(c.get("layout_ink", {}), passed):
            return "non-pixel"
        if mode == "native-image-paint-list-rgb":
            keys = {"bounds", "clip", "source", "opacity", "rgb"}
            return "native-image" if keys <= c.get("image_draw", {}).keys() else "non-pixel"
        if mode == "native-relayout-paint-list-rgb" and not c.get("relayout_steps"):
            return "non-pixel"
        if mode == "native-gradient-paint-list-rgb":
            bands, draws = c.get("host_bands", []), c.get("draws", [])
            if (not isinstance(bands, list) or len(bands) < 2 or not isinstance(draws, list)
                    or not all(isinstance(d, dict) and {"bounds", "clip", "rgb"} <= d.keys() for d in draws)
                    or not any(draws[i:i+len(bands)] == bands for i in range(len(draws)))):
                return "non-pixel"
        return "native-paint"
    if ((kind == "paint" and mode == "native-paint-list-rgb") or
            (kind == "stack" and mode in ("native-display-transition-rgb", "native-shared-stacking-rgb"))):
        return "native-paint"
    return "layout-raster"


def classify(selected, checks):
    methods = defaultdict(set)
    counts = Counter()
    refs = {name for name, row in selected.items() if row["type"] in ("reftest", "print-reftest")}
    for check in checks:
        if check["file"] in refs and check["status"] in ("passed", "failed"):
            methods[check["file"]].add(_method(check))
    for name in sorted(refs):
        # A URL may also have scroll or CSS assertions. Count the pixel
        # comparison once; report.summarize still requires every assertion.
        seen = methods[name]
        native = sorted(seen & NATIVE)
        method = native[0] if native else "layout-raster" if "layout-raster" in seen else "non-pixel"
        selected[name]["reference_evidence"] = method
        counts[method] += len(selected[name]["urls"])
    return dict(counts)
