"""Geometry checks for static legacy Opera reftests."""
import re

from . import classic_ink_control, reference_classic_rows as rows
from . import reference_classic_text as text, reference_classic_nested as nested
from .reference_classic_source import Classic, available, native
from .reference_labels import defaults
from .reference_source import local_pair

TARGET = re.compile(r"flexbox_(?:direction-column(?:-reverse)?|rtl-direction|margin(?:-left-ex)?|"
                    r"direction-row-reverse|stf-table-singleline(?:-2)?|flex-none-wrappable-content|"
                    r"align-items-stretch-2|inline|order-box|"
                    r"visibility-collapse(?:-line-wrapping)?|item-(?:(?:top-|bottom-)?float|vertical-align)|"
                    r"order-abspos-space-around|object|generated(?:-nested-flex|-flex)?|nested-flex|"
                    r"writing_mode_vertical_lays_out_contents_from_top_to_bottom)\.html")


def _build(test, target, face, em):
    if test.ahem:
        return text.build(test, target, face, em)
    groups = target.roots[0]["children"]
    if len(target.roots) == 2 or test.roots[0].get("text") or len(groups) > 1 and all(g["children"] for g in groups):
        return nested.build(test, target, face, em)
    for doc in test, target:
        doc.resolve(em)
    if test.caption != target.caption or test.available != target.available:
        raise ValueError("different contexts")
    host, = test.roots
    control, = target.roots
    if not host["style"] and not control["style"]:
        host, = host["children"]
        control, = control["children"]
    s, r = host["style"], control["style"]
    if any(s.get(k) != r.get(k) for k in ("background", "border", "margin")):
        raise ValueError("different panel paint or flow")
    if s.get("display") != "flex":
        if len(host["children"]) != 1 or host["children"][0]["style"].get("display") != "flex":
            raise ValueError("unknown block host")
    box = native(host, face, em, root=True)
    box["available_width"] = available(test, host)
    if not box.get("flex"):
        if box["style"] or "width" in s or "height" in s or "margin" in s:
            raise ValueError("requires a normal auto-sized block")
        # DocumentBlock models a flow root using a single Flex item. Let
        # this proxy fill the available inline size, keeping height auto.
        box.update(flow_root=True, style="flex-grow:1")
    plan, probes = rows.plan(host, control, available(target, control), face, em)
    return dict(expected=plan, boxes=[box, *probes], comparison="classic-row-geometry",
                **classic_ink_control.attach(host, control))


def collect(path, row, ref, browser):
    try:
        face, em = defaults(browser)
        test, target = local_pair(path, row, ref, Classic, folder="reference" if "/reference/" in ref else None)
        return [dict(kind="reftest", name=path.name, reference=ref,
                     **_build(test, target, face, em))]
    except (TypeError, KeyError, ValueError, IndexError):
        return []


def compare(case, results):
    if case["comparison"] == "classic-inline-run":
        return nested.compare(case, results)
    actual, *readings = results
    probes = []
    for group in readings:
        (x, y, w, h), = group
        if x or y or min(w, h) <= 0:
            raise ValueError("invalid intrinsic measurement")
        probes.append((w, h))
    control = rows.frames(case["expected"], probes)
    delta = max(abs(x - y) for rect, goal in zip(actual, control, strict=True)
                for x, y in zip(rect, goal, strict=True) if y is not None)
    return dict(status="passed" if delta <= .001 else "failed", actual=actual, control=control,
                probes=probes, max_difference=delta)
