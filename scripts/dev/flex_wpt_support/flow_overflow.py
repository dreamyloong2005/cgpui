"""Scroll area geometry, clipped content and CSSOM, excluding OS scrollbar chrome."""
import re

from . import flow_overflow_area, flow_overflow_auto, flow_overflow_controls, flow_overflow_dynamic
from .flow_overflow_source import read

_TARGET = re.compile(r"(?:overflow-(?:area-00[1-3]|auto-00[57]|top-left)|min-size-auto-overflow-clip)\.html")


def collect(path, row, browser=None):
    name = path.name
    if row["type"] != "reftest" or path.parent.name != "css-flexbox" or not _TARGET.fullmatch(name):
        return []
    try:
        dynamic = name == "overflow-auto-007.html"
        test, control, ref = read(path, row, dynamic)
        if test.generated != (name == "overflow-auto-005.html"):
            raise ValueError("unexpected generated panel")
        if test.generated:
            cases = flow_overflow_auto.collect(test, control)
        elif dynamic:
            cases = flow_overflow_dynamic.collect(test, control, browser)
        elif name.startswith("overflow-area-"):
            cases = flow_overflow_area.collect(test, control, name.endswith("003.html"))
        elif name == "overflow-top-left.html":
            cases = flow_overflow_controls.blocks(test, control, browser)
        else:
            cases = flow_overflow_controls.clip(test, control)
        if not cases:
            raise ValueError("missing overflow controls")
        if cases[0]["kind"] == "flows" and "surface" not in cases[0]:
            from .overflow_ink_control import attach
            attach(cases[0], zip(test.roots, control.roots, strict=True))
        for i, case in enumerate(cases):
            case.update(name=f"{name} #{i+1}", reference=ref)
        return cases
    except (ValueError, TypeError, KeyError, IndexError, OSError) as exc:
        return [dict(kind="unsupported", name=name, reason=f"overflow controls: {exc}")]
