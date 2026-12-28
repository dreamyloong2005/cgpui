"""Validate observed labels and resources before crediting a content panel."""


def _items(items):
    return isinstance(items, list) and items and all(
        isinstance(i, dict) and isinstance(i.get("text", ""), str) for i in items)


def classic(panel, items):
    if not _items(items):
        return False
    words = [(w, i.get("clip", False)) for i in items for w in i.get("text", "").split()]
    return (panel.get("rectangles") and panel.get("control_rectangles") and
            panel.get("glyph_runs") == [w for w, _ in words] and
            panel.get("clipped") == sum(bool(clip) for _, clip in words))


def _details(ink, panel, prefix):
    items = panel.get("items") if isinstance(panel, dict) else None
    letters, images = ink.get(prefix + "ahem"), ink.get(prefix + "images")
    return (_items(items) and isinstance(letters, list) and isinstance(images, list) and
            len(letters) == sum(len(i.get("text", "").split()) for i in items) and
            len(images) == sum("resource" in i for i in items) and
            all(isinstance(v, dict) and {"bounds", "rgb"} <= v.keys() for v in letters + images) and
            all(v.get("kind") == "ahem" for v in letters) and
            all(v.get("source") == "canvas" and v.get("size") for v in images))


def basis(ink, subject, target):
    draws = ink.get("draws")
    return (ink.get("viewport") == [800, 600] and isinstance(draws, list) and draws and
            all(isinstance(d, dict) and "kind" in d for d in draws) and
            _details(ink, subject, "") and _details(ink, target, "control_") and
            ink["images"] == [d for d in draws if d["kind"] == "image"] and
            ink["ahem"] == [d for d in draws if d["kind"] == "ahem"])


def _empty(frames):
    return (isinstance(frames, list) and frames and
            all(isinstance(r, list) and len(r) == 4 and r[3] == 0 for r in frames) and frames[0][2] > 0)


def _generated(ink, items, actual, control):
    viewport = ink.get("viewport")
    keys = ("rectangles", "control_rectangles", "glyph_runs", "control_glyph_runs", "images")
    if not (_items(items) and isinstance(viewport, list) and len(viewport) == 4 and
            all(isinstance(ink.get(k), list) for k in keys)):
        return False
    if len(ink["images"]) != sum("resource" in i for i in items) or not all(
            isinstance(d, dict) and {"size", "source", "sha256", "rgb"} <= d.keys() for d in ink["images"]):
        return False
    if not any(ink[k] for k in keys):
        return viewport[-1] == 1 and _empty(actual) and _empty(control)
    return ((ink["rectangles"] or ink["glyph_runs"]) and
            (ink["control_rectangles"] or ink["control_glyph_runs"]))


def generated(case, panels, source):
    actual, control = case.get("actual"), case.get("control")
    return (all(isinstance(side, list) and len(side) == len(panels) for side in (actual, control)) and
            all(_generated(*args) for args in zip(panels, source, actual, control, strict=True)))
