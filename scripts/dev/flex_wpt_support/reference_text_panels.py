"""Flex text panels vs floated, normal-flow and zero-width controls."""
import re

from .flows_source import cascade
from .reference_alignment_source import Alignment, geometry, run
from .reference_labels import defaults
from .reference_source import local_pair
from .reference_text_controls import compare
from . import generated_text_panels, reference_text_order, reference_text_wrap

TARGET = re.compile(r"flexbox-(?:anonymous-items-001|order-only-flexitems)\.html|"
                    r"(?:css-box-justify-content|multiline-column-max-height)\.html|"
                    r"flexbox-sizing-(?:horiz|vert)-002\.xhtml|auto-height-with-flex\.html|"
                    r"flexbox-collapsed-item-baseline-001\.html")
__all__ = ["TARGET", "collect", "compare"]


def _host(s):
    props = {k: v for k, v in s.items() if k not in ("margin-right", "margin-bottom", "margin")}
    box = geometry(props, child=False)
    if s.get("float") == "left":
        box["shrink_to_fit"] = True
    return dict(box, children=[])


def _item(node, family, em):
    css = dict(node["style"])
    visibility = css.pop("visibility", "visible")
    if css.pop("color", None) not in (None, "transparent") or visibility not in ("visible", "collapse"):
        raise ValueError("unsupported text appearance")
    child = geometry(css)
    if visibility == "collapse":
        child["style"] += ";visibility:collapse"
    # A trailing br terminates the last line; no subsequent line is generated.
    return dict(child, **run(dict(node, text=node["text"].removesuffix("\0")), family, em))


def _panel(host, target, family, em, available, probes):
    s, t = host["style"], target["style"]
    if s.get("display") != "flex" or any(s.get(k) != t.get(k) for k in (
            "border", "background", "margin-right", "margin-bottom", "margin", "float", "font-size")):
        raise ValueError("different panel decoration")
    box = dict(_host(s), available_width=available)
    controls = _host(t)
    actual, goal = [], []
    for source, native, visible in [(host, box, actual), (target, controls, goal)]:
        for i, child in enumerate(source["children"], 1):
            css = child["style"]
            if "\0" in child["text"].removesuffix("\0"):
                raise ValueError("expected a single label line")
            entry = _item(child, family, em)
            native["children"].append(entry)
            if css.get("visibility") == "collapse" or css.get("color") == "transparent":
                if css.get("color") and (entry.get("width") != 0 or entry.get("min_width") != 0):
                    raise ValueError("nonzero transparent control")
                continue
            visible.append((i, child["text"], css.get("background"), css.get("font-size")))
    if not actual or [a[1:] for a in actual] != [b[1:] for b in goal]:
        raise ValueError("unequal visible labels")
    if t.get("display") == "flex":
        probes.append(dict(controls, available_width=available))
        return box, dict(side="collapsed", visible=[a[0] for a in actual], target=[b[0] for b in goal])
    if t.keys() - {"border", "background", "width", "height", "font-size", "float", "margin-right", "margin-bottom"}:
        raise ValueError("unexpected block control")
    for node in target["children"]:
        if node["style"].keys() - {"width", "height", "font-size"}:
            raise ValueError("styled block label")
        probes.append(dict(measure_text=True, **run(dict(node, text=node["text"].removesuffix("\0")), family, em)))
    return box, dict(side="block", style=t, count=len(goal), available=available,
                     compare_extent=s.get("flex-direction") == "column")


def collect(path, row, ref, browser):
    try:
        if path.stem in ("css-box-justify-content", "multiline-column-max-height"):
            return [dict(kind="reftest", comparison="text-panel-controls", name=path.name, reference=ref,
                         **reference_text_wrap.build(path, row, ref, browser))]
        family, em = defaults(browser)
        if path.stem in ("flexbox-anonymous-items-001", "flexbox-order-only-flexitems"):
            return [dict(kind="reftest", comparison="text-panel-controls", name=path.name, reference=ref,
                         **reference_text_order.build(path, row, ref, family, em))]
        sub = "reference" if ref.startswith("/css/css-flexbox/reference/") else None
        a, b = local_pair(path, row, ref, Alignment, folder=sub)
        cascade(a, em)
        cascade(b, em)
        if a.available != b.available or a.breaks or b.breaks:
            raise ValueError("different block context")
        boxes, plans, probes = [], [], []
        for host, target in zip(a.roots, b.roots, strict=True):
            box, plan = _panel(host, target, family, em, a.available, probes)
            boxes.append(box)
            plans.append(plan)
        return [dict(kind="reftest", comparison="text-panel-controls", name=path.name,
                     reference=ref, boxes=boxes+probes, expected=plans, **generated_text_panels.blocks(a, b, plans))]
    except (ValueError, KeyError, TypeError, IndexError) as exc:
        return [dict(kind="unsupported", name=path.name, reason=f"text panel: {exc}")]
