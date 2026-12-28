"""Check baseline export by placing each WPT inline-flex beside a fixed baseline marker."""
import re

from .reference_alignment_source import metrics, pair
from . import reference_baseline_atomic as atomic
from . import reference_baseline_ink as ink
from .reference_baseline_flow import centered, inline
from .reference_baseline_source import Line, inputs
from .reference_labels import defaults

TARGET = re.compile(r"flexbox-baseline-(?:(?:empty|single-item|multi-item-(?:horiz|vert))-001[ab]|"
                    r"align-self-baseline-(?:horiz|vert)-001|multi-line-(?:horiz-00[1-4]|vert-00[12]))\.html")


def collect(path, row, ref, browser):
    try:
        face, em = defaults(browser)
        test, control, _ = pair(path, row, ref, em, Line)
        if not test.words or test.words[0][0] != 0 or test.body != control.body:
            raise ValueError("different outer baselines")
        isolated = test.words == [(0, "A")]
        if not isolated and test.words[0][1] != "a":
            raise ValueError("unsupported leading word")
        boxes, expected, probes = [], [], []
        panels, paint = [], []
        controls = control.roots.copy()
        if test.words != control.words:
            first = controls.pop(0)
            if (not control.ahem or control.words or first.get("text") != "a" or
                    first["style"] != {"display": "inline-block", "margin-top": "12px", "vertical-align": "top"}):
                raise ValueError("unmatched line prefix")
        for a, b in zip(test.roots, controls, strict=True):
            build = atomic.build if isolated else inputs
            host, plan = build(a, b, test.body, face, em, probes)
            expected.append(plan)
            panels.append(ink.source(a))
            paint.append(ink.control(b, plan, test.body, face, em))
            # The synthetic marker isolates the exported baseline from surrounding
            # prose and makes it observable in a layout-only result.
            marker = dict(inline_block=True, width=1, height=128)
            boxes.append(dict(block_host=True, available_width=784, inline_em=1, children=[marker, host]))
        return [dict(kind="reftest", name=path.name, comparison="exported-inline-baselines", reference=ref,
                     boxes=boxes + probes, expected=expected, ahem=test.ahem, isolated=isolated,
                     surface=dict(baselines=panels), baselines_controls=paint)]
    except (ValueError, KeyError, TypeError, IndexError):
        return []


def _groups(case, it):
    controls = [(centered if plan["css"]["display"] == "inline-flex" else inline)(plan, it)
                for plan in case["expected"]]
    if case["ahem"]:
        # Top-aligned columns and the leading glyph have author-specified offsets.
        # Each column starts with the first reference glyph's own line box.
        above = max(c[2] for c in controls)
        for c, plan in zip(controls, case["expected"], strict=True):
            c[2] = above - int(plan["css"].get("margin-top", "0").removesuffix("px"))
    expected = []
    for (w, h, base, labels), plan in zip(controls, case["expected"], strict=True):
        top = 128 - base
        cells = [[0, 0, 784, 128 + max(.2, h - base)], [0, 0, 1, 128], [1, top, w, h]]
        for i in range(plan["count"]):
            if i not in labels:
                # Visibility:hidden still participates in native layout.
                cells.append([])
            else:
                x, y, *size = labels[i]
                cells.append([x + 1, top + y, *size])
        expected.append(cells)
    return expected


def compare(case, results):
    n = len(case["expected"])
    actual, probes = results[:n], list(metrics(results[n:]))
    it = iter(probes)
    expected = ([atomic.frames(plan, it) for plan in case["expected"]]
                if case["isolated"] else _groups(case, it))
    if next(it, None) is not None:
        raise ValueError("unexpected probes")
    error = max(abs(value - target) for frame, control in zip(actual, expected, strict=True)
                for rect, want in zip(frame, control, strict=True) for value, target in zip(rect[:len(want)], want, strict=True))
    return dict(status="passed" if error <= .001 else "failed", max_difference=error,
                actual=actual, control=expected, probes=probes)
