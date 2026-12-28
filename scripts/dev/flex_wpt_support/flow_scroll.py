"""Scroll-related reftests exercise both retained layout and native scroll metrics."""
from math import isfinite

from . import flow_scroll_content, flow_scroll_dynamic, flow_scroll_fixed, flow_scroll_source
from . import flow_scroll_axes, flow_scroll_matrix, flow_percent, flow_percent_edges

_FIXED = {"layout-algorithm_algo-cross-line-001.html", "layout-algorithm_algo-cross-line-002.html",
          "percentage-size-subitems-001.html", "item-with-max-height-and-scrollbar.html"}
_DYNAMIC = {"flex-child-percent-basis-resize-1.html", "overflow-auto-001.html", "position-absolute-scrollbar-freeze.html"}
_OTHERS = {"content-height-with-scrollbars.html": flow_scroll_content, "cross-axis-scrollbar.html": flow_scroll_axes}
_OTHERS.update(dict.fromkeys(("scrollbars.html", "scrollbars-auto.html", "scrollbars-no-margin.html"), flow_scroll_matrix))
_OTHERS.update(dict.fromkeys(flow_percent.NAMES, flow_percent))


def collect(path, row, browser=None):
    name = path.name
    if row["type"] != "reftest" or path.parent.name != "css-flexbox" or name not in _FIXED | _DYNAMIC | _OTHERS.keys():
        return []
    try:
        test, ref, target = flow_scroll_source.read(path, row)
        if name not in _DYNAMIC and _OTHERS.get(name) not in (flow_scroll_axes, flow_scroll_matrix) and (
                test.scripts or test.pseudo or test.helper):
            raise ValueError("unexpected scroll program")
        module = flow_scroll_dynamic if name in _DYNAMIC else _OTHERS.get(name, flow_scroll_fixed)
        cases = module.collect(test, ref, name)
        if name in ("flex-child-percent-basis-resize-1.html", "percentage-heights-004.html",
                    "position-fixed-001.html", "overflow-auto-001.html"):
            from . import scroll_text_ink_plan
            scroll_text_ink_plan.attach(cases[0], test, ref)
        elif cases[0]["comparison"] == "scroll-fixed-controls":
            from . import scroll_fixed_ink
            scroll_fixed_ink.attach(cases[0], test, ref)
        for i, case in enumerate(cases):
            case.update(name=f"{name} #{i+1}", reference=target)
        return cases
    except (ValueError, TypeError, KeyError, IndexError, OSError) as exc:
        return [dict(kind="unsupported", name=name, reason=f"scroll controls: {exc}")]


def compare(case, results):
    if not results or len(results) != len(case["boxes"]) or any(
            not frames or any(len(rect) != 4 or not all(map(isfinite, rect)) or min(rect[2:]) < 0 for rect in frames)
            for frames in results):
        return dict(status="failed", actual=results, reason="invalid native scroll geometry")
    if case["comparison"] == "scroll-matrix":
        return flow_scroll_matrix.compare(case, results)
    if case["comparison"] == "scroll-strips":
        return flow_scroll_axes.compare(case, results)
    if case["comparison"] == "scroll-shrink-fixed":
        return flow_percent_edges.compare(case, results)
    if case["comparison"] == "scroll-fixed-controls":
        ok = bool(results) and results == case["expected"]
        return dict(status="passed" if ok else "failed", actual=results)
    if case["comparison"] in ("scroll-clipped-labels", "scroll-zero-width", "scroll-reveal"):
        return flow_scroll_dynamic.compare(case, results)
    raise ValueError("unknown scroll comparison")
