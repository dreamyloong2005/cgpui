"""XHTML alignment strip adaptation. No native sizing of the reference."""
from math import isfinite
import re

from .reference_strips_control import control
from .reference_strips_source import geometry, read
from .reference_strips_spacing import BODY_WIDTH, groups, spacing
from .reference_strips_spacers import expand, flatten
from .reference_strips_edges import edged
from . import reference_strips_viewport, strip_nested_styles
from .reference_source import local_pair

TARGET = re.compile(r"flexbox-(?:justify-content-.+|margin-auto-horiz-00[12]|mbp-horiz-00[1-4].*|"
                    r"basic-block-(?:horiz|vert)-001v?)\.xhtml")


def collect(path, row, ref):
    try:
        test, target = local_pair(path, row, ref, read)
        shift = [r - t for t, r in zip(test.origin, target.origin, strict=True)]
        vertical = "-vert-" in path.name or "-wmvert-" in path.name
        mixed = path.name.endswith(("horiz-005.xhtml", "horiz-006.xhtml"))
        spacers = path.name.startswith(("flexbox-basic-block-", "flexbox-mbp-"))
        boxes, expected, identities = [], [], []
        shells, strips = [], []
        for host, other in zip(test.roots, groups(target) if mixed else target.roots, strict=True):
            if host["style"].get("display") != "flex" or not host["children"]:
                raise ValueError("missing test flex host")
            if path.name in ("flexbox-margin-auto-horiz-002.xhtml", "flexbox-mbp-horiz-004.xhtml"):
                box, colors, frames = edged(host, other)
                strips.append(strip_nested_styles.placed(strip_nested_styles.walk(other), frames))
                boxes.append(box)
                identities.append(colors)
                expected.append(frames)
                continue
            box, paint, margins = geometry(host, root=True)
            keys, children = [], []
            for item in host["children"]:
                child, visual, _ = geometry(dict(item, children=[]) if spacers else item)
                if not any(visual) or "display" in item["style"]:
                    raise ValueError("unexpected unpainted or non-block test item")
                keys.append(visual)
                children.append(child)
            if mixed:
                if any(paint) or any(shift):
                    return []
                box["available_width"] = BODY_WIDTH
                frames, layers = spacing(other, keys, margins)
            else:
                if spacers:
                    other, nested = flatten(other, vertical)
                frames, appearance, offsets, layers = control(other, keys, shift, vertical, margins)
                if spacers:
                    layers = list(strip_nested_styles.spacers(layers, nested))
                    frames = expand(host, children, frames, nested)
                if paint != appearance or margins != offsets:
                    raise ValueError("incompatible strip backgrounds or margins")
            boxes.append(dict(box, children=children))
            expected.append(frames)
            identities.append(keys)
            shells.append(paint)
            strips.append(layers)
        flow = reference_strips_viewport.flow(test, target, vertical)
        if path.name.startswith("flexbox-justify-content-"):
            surface = dict(strips=True, shells=shells)
        else:
            surface = dict(strips=True, nested=[strip_nested_styles.brushes(h) for h in test.roots])
        return [dict(kind="reftest", name=path.name, reference=ref, comparison="strip-border-boxes", flow=flow, surface=surface,
                     boxes=boxes, expected=expected, identities=identities, strip_controls=strips)]
    except (ValueError, TypeError, KeyError, ZeroDivisionError):
        return []


def compare(case, results):
    peak = 0
    for group, control_frames in zip(results, case["expected"], strict=True):
        for rect, ref in zip(group, control_frames, strict=True):
            if len(rect) != 4 or not all(map(isfinite, rect)) or min(rect[2:]) < 0:
                raise ValueError("invalid strip geometry")
            for n, v in zip(rect, ref, strict=True):
                if v is not None:
                    peak = max(peak, abs(n - v))
    result = dict(status="passed" if peak <= 0.0001 else "failed", actual=results, max_difference=peak)
    if case["comparison"] == "strip-border-boxes" and case.get("flow"):
        result["viewport"] = reference_strips_viewport.diagnose(case["flow"], results, case["expected"])
    return result
