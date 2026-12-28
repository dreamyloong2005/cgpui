"""Verify collapsed Flex items against the WPT's explicit zero-width struts."""
import re

from . import strut_surface

from .position_style import dimensions, px
from .reference_strips_source import read
from .reference_source import local_pair

TARGET = re.compile(r"flexbox-collapsed-item-horiz-00[1-3]\.html")


def _subject(host):
    s = host["style"]
    if s.get("display") != "flex" or s.get("float") != "left":
        raise ValueError("unexpected collapse panel")
    box, _ = dimensions(s)
    children = []
    for item in host["children"]:
        t = dict(item["style"])
        if item["children"] or t.keys() - {"visibility", "width", "height", "flex", "background"}:
            raise ValueError("unexpected collapse item")
        t.pop("background", None)
        visibility = t.pop("visibility", None)
        child, _ = dimensions(t, child=True)
        if visibility:
            child["style"] += ";visibility:" + visibility
        children.append(child)
    return dict(box, children=children, shrink_to_fit=True)


def _control(host, subjects):
    s = host["style"]
    if (s.keys() - {"display", "width", "height", "background", "margin", "border", "float",
                    "flex-wrap", "align-content", "align-items"}
            or s.get("align-content") not in (None, "flex-start", "stretch")
            or s.get("align-items") not in (None, "flex-start") or s["border"] != "1px dotted black"):
        raise ValueError("unsupported fixed strut row")
    rows = [[]]
    limit = px(s["width"]) if "width" in s else None
    used = 0
    for item, test in zip(host["children"], subjects, strict=True):
        t = item["style"]
        if (item["children"] or t.keys() - {"width", "height", "flex", "background"}
                or t.get("flex") not in (None, "1 auto") or limit is not None and "flex" in t):
            raise ValueError("unexpected strut placement")
        w = px(t["width"])
        if (not w) != (test["style"].get("visibility") == "collapse"):
            raise ValueError("missing zero-width strut")
        if limit is not None and used + w > limit:
            if w > limit or s.get("flex-wrap") != "wrap":
                raise ValueError("control requires flexing")
            rows.append([])
            used = 0
        rows[-1].append((used, w, px(t["height"]) if "height" in t else None))
        used += w
    frames, top = [], 1
    for row in rows:
        line = max(h or 0 for _, _, h in row)
        for x, w, h in row:
            if not w:
                # The control strut has a height but no area. In the native
                # tree a collapsed element has no box, only a line contribution.
                frames.append([None, None, 0, 0])
            else:
                frames.append([1 + x, top, w, line if h is None else h])
        top += line
    height = px(s["height"]) if "height" in s else top - 1
    if height > top - 1:
        raise ValueError("unmodeled alignment space in control")
    return [[0, 0, 2 + (used if limit is None else limit), 2 + height], *frames]


def collect(path, row, ref):
    try:
        test, target = local_pair(path, row, ref, read)
        if test.origin != target.origin:
            return []
        boxes, expected = [], []
        shells, identities, strips = [], [], []
        flow = dict(origin=test.origin, margins=[], clear=[])
        for host, control in zip(test.roots, target.roots, strict=True):
            if (host["style"] | {"background": None}) != (control["style"] | {"background": None}):
                raise ValueError("different collapse host styles")
            if host["style"] == {"clear": "both"} and not (host["children"] or control["children"]):
                flow["clear"].append(len(boxes))
                continue
            boxes.append(_subject(host))
            expected.append(_control(control, host["children"]))
            shell, *items = strut_surface.brushes(host)
            shells.append(shell)
            identities.append(items)
            flow["margins"].append(strut_surface.margin(host["style"]))
            strips.append(strut_surface.layers(control, expected[-1]))
        if not boxes:
            return []
        return [dict(kind="reftest", name=path.name, reference=ref, comparison="strut-border-boxes",
                     boxes=boxes, expected=expected, identities=identities, strip_controls=strips,
                     surface=dict(strips=True, shells=shells, strut_flow=flow))]
    except (ValueError, KeyError, TypeError):
        return []
