"""Require the layer records associated with each native flow comparison."""
import re


def _layers(records, fields):
    return (isinstance(records, list) and bool(records) and
            all(isinstance(d, dict) and fields <= d.keys() for d in records))


def _digest(value):
    return isinstance(value, str) and re.fullmatch("[0-9a-f]{64}", value)


def paired(c, key, passed, digest_pair):
    pair = c.get(key)
    if not digest_pair(pair, passed):
        return False
    steps = 1 + len(c.get("during", [])) if "before" in c else 0
    return (pair.get("relayout_steps") == steps and
            all(isinstance(pair.get(side), dict) and pair[side].get("sha256") == pair[digest]
                for side, digest in (("subject", "actual_sha256"), ("control", "control_sha256"))))


def figure(case, ink):
    if not _layers(ink.get("draws"), {"kind", "bounds", "rgb", "clip"}):
        return False
    kind = case.get("comparison")
    if kind == "figure-replaced-border-boxes":
        images = ink.get("images")
        return (_layers(images, {"bounds", "clip", "id", "size", "source", "rgb", "sha256"}) and
                all(_digest(d["sha256"]) for d in images) and
                sum(d["kind"] == "image" for d in ink["draws"]) == len(images))
    if kind == "figure-fullwidth-label-boxes":
        labels = case.get("labels")
        if not isinstance(labels, list) or not all(isinstance(t, list) and t and isinstance(t[0], str)
                                                   for t in labels):
            return False
        n = sum(len(t[0].replace("\x00", "")) for t in labels)
        for k in ("glyphs", "control_glyphs"):
            records = ink.get(k)
            if not (_layers(records, {"label", "bounds", "rgb", "alpha_sha256"}) and len(records) == n
                    and all(_digest(d["alpha_sha256"]) for d in records)):
                return False
        return True
    return kind == "figure-vertical-atomic-rgb"


def document_item(case, ink):
    views = [ink.get("subject"), ink.get("control")]
    bounds = ink.get("bounds")
    return (_layers(views, {"sha256", "width", "height", "rectangles", "glyph_runs"}) and
            [v["sha256"] for v in views] == [ink["actual_sha256"], ink["control_sha256"]] and
            isinstance(bounds, list) and bool(bounds) and len(bounds) == len(case.get("boxes", [])))
