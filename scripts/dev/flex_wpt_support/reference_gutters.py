"""Multiline, percentage and vertical gutters checked against independent controls."""
import re
from . import strip_nested_styles

from .flows_source import cascade
from .position_style import edges
from .reference_alignment_source import Alignment, geometry
from .reference_gutter_lines import frame, strip
from .reference_source import local_pair

TARGET = re.compile(r"flexbox-column-row-gap-00[1-4]\.html")


def _controls(other):
    s = other["style"]
    if s.get("display") == "flex":
        return strip(other), other["children"]
    e, (w, h) = frame(s)
    frames, labels = [[0, 0, w+2*e, h+2*e]], []
    x = y = e
    for line in other["children"]:
        css = line["style"]
        floated = css.get("float") == "left"
        mt, mr, mb, ml = edges(css, "margin").values()
        (_, _, width, height), *items = strip(line)
        frames.extend([a+x+ml, b+y+mt, c, d] for a, b, c, d in items)
        labels.extend(line["children"])
        if floated:
            x += width + ml + mr
        else:
            y += height + mt + mb
    return frames, labels


def _build(test, target):
    boxes, expected, controls = [], [], []
    for doc in (test, target):
        cascade(doc, 16)
    for host, other in zip(test.roots, target.roots, strict=True):
        s, r = host["style"], other["style"]
        if (s["display"] != "flex" or edges(s, "margin") != edges(r, "margin") or
                any(s.get(k) != r.get(k) for k in ("float", "border", "background"))):
            raise ValueError("different panel styles")
        frames, labels = _controls(other)
        controls.append(strip_nested_styles.placed([other, *labels], frames))
        gaps = {k: s[k] for k in ("row-gap", "column-gap")}
        box = geometry({k: v for k, v in s.items() if k not in gaps}, child=False)
        box["style"] += "".join(f";{k}:{v}" for k, v in gaps.items())
        box["children"] = []
        for child, item in zip(host["children"], labels, strict=True):
            t = child["style"]
            if child["children"] or child.get("text") or any(
                    t[k] != item["style"][k] for k in ("border", "background")):
                raise ValueError("mismatched gutter contents")
            box["children"].append(geometry(t))
        boxes.append(box)
        expected.append(frames)
    return dict(boxes=boxes, expected=expected, comparison="strip-border-boxes", strip_controls=controls,
                flow=strip_nested_styles.gutters(test.roots),
                surface=dict(strips=True, nested=[strip_nested_styles.brushes(h) for h in test.roots]))


def collect(path, row, ref):
    try:
        pair = local_pair(path, row, ref, Alignment)
        return [dict(kind="reftest", name=path.name, reference=ref, **_build(*pair))]
    except (TypeError, KeyError, ValueError, IndexError):
        return []
