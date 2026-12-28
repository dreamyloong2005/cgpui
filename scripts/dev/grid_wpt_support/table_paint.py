"""Strict same-paint comparison for reflowed and freshly laid-out table documents."""
from hashlib import sha256
import math

from . import protocol


def _numbers(tokens):
    values = list(map(float, tokens))
    if not all(map(math.isfinite, values)):
        raise ValueError("nonfinite table layout or paint")
    return values


def _text(parts, text):
    if len(parts) < 13 or parts[8] != text.encode().hex():
        raise ValueError("missing or different native table text")
    count = int(parts[12])
    if not 0 < count <= 512 or len(parts) != 13 + 12 * count:
        raise ValueError("missing glyphs in table text")
    if min(_numbers(parts[10:12])) <= 0:
        raise ValueError("invalid native font")
    bytes.fromhex(parts[9])
    for start in range(13, len(parts), 12):
        fields = parts[start:start+12]
        _numbers(fields[:11])
        if fields[11] != "-":
            bytes.fromhex(fields[11])
    # The raw comparison retains all native glyph IDs, placements, advances
    # and face keys. Keep local font paths out of published JSON reports.
    digest = sha256(" ".join(parts[9:]).encode()).hexdigest()
    return dict(text=text, glyphs=count, glyph_digest=digest)


def _trace(case, source):
    history, *commands = source.split(";")
    values = _numbers(history.split())
    if len(values) != 4 * case["phases"] or min(values) <= 0:
        raise ValueError("missing table reflow")
    frames = [values[i:i+4] for i in range(0, len(values), 4)]
    if "narrow_vw" in case["context"]:
        if not frames[0][0] == frames[2][0] > frames[1][0]:
            raise ValueError("missing narrow and restore reflow")
    elif case.get("to") and frames[0][3] <= frames[1][3]:
        raise ValueError("min-height mutation did not shrink table")
    labels = case["underlying"].split("\x1e")
    backgrounds = sum("fill_r" in b for b in (case["context"], *case["children"]))
    if len(commands) != backgrounds + len(labels) or not backgrounds:
        raise ValueError("missing table paint layers")
    summary = []
    for i, raw in enumerate(commands):
        parts = raw.split()
        if len(parts) < 8 or parts[0] != ("R" if i < backgrounds else "T"):
            raise ValueError("unexpected table paint order")
        values = _numbers(parts[1:8])
        if min(values[2:4]) <= 0 or not all(0 <= c <= 1 for c in values[4:]):
            raise ValueError("invalid table bounds or color")
        paint = dict(rect=values[:4], rgb=values[4:])
        if parts[0] == "T":
            paint.update(_text(parts, labels[i-backgrounds]))
        elif len(parts) != 8:
            raise ValueError("extra table paint fields")
        summary.append(paint)
    return commands, dict(frames=frames, paint=summary)


def compare(case, value, references):
    target = case.get("reference_case")
    if not target or len(references) != 1 or references[0][0] != "ok":
        return dict(status="failed", error="missing native table reference")
    if (protocol.request(0, case) == protocol.request(0, target) or target.get("phases") != 1
            or case.get("phases") not in (2, 3)):
        return dict(status="failed", error="expected one reflow and an independent static table")
    try:
        actual, measured = _trace(case, value)
        expected, reference = _trace(target, references[0][1])
    except ValueError as error:
        return dict(status="failed", error=str(error))
    return dict(status="passed" if actual == expected else "failed", actual=measured,
                reference_paint=reference, comparison="ordered native solid and glyph commands")
