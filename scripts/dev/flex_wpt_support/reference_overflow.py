"""Use CGPUI's native PaintList and clip rectangles for overflow diagrams."""
import re

from .flows_source import Panel, cascade
from .position_style import PALETTE, px
from .reference_alignment_source import geometry
from .reference_overflow_flow import frames
from .reference_source import local_pair

TARGET = re.compile(r"flexbox-overflow-(?:horiz|vert)-00[1-5]\.html")


def _native(node):
    css = dict(node["style"])
    overflow = css.pop("overflow", "visible")
    if (overflow not in ("visible", "hidden", "auto", "scroll") or css["display"] != "flex" or
            css.keys() - {"background", "height", "width", "display", "float", "margin-right", "margin-bottom",
                          "flex-direction", "align-items", "align-content", "flex-wrap", "justify-content"}):
        raise ValueError("unexpected overflow container")
    box = dict(geometry(css, False), children=[])
    clip = overflow != "visible"
    if clip:
        box.update(scrollable_x=True, scrollable_y=True)
    ink = [dict(fill=PALETTE[css["background"]], clip=clip)]
    for item in node["children"]:
        s = dict(item["style"])
        border = s.pop("border", None)
        if (item["children"] or item.get("text") or s.keys() - {"background", "height", "width", "flex",
                                                                  "margin-right", "margin-bottom", "border-width"}):
            raise ValueError("unexpected overflow item")
        child = geometry(s)
        color = PALETTE[s["background"]]
        if border is not None:
            if border != "solid coral":
                raise ValueError("unsupported border paint")
            # The rectangular paint protocol only emits background fills.
            # Retain real edge dimensions; paint the inner content as a
            # stretched solid child, leaving the border color around it.
            ink.append(dict(fill=0xff7f50))
            child.update(flex=True, children=[dict(style="flex:1")])
        ink.append(dict(fill=color))
        box["children"].append(child)
    return box, ink


def collect(path, row, ref):
    try:
        test, control = local_pair(path, row, ref, Panel)
        for doc in test, control:
            if doc.scripts or doc.caption or doc.headings:
                raise ValueError("unexpected overflow content")
            cascade(doc, 16)
        boxes, layers, expected = [], [], []
        # Provide headroom for negative centered overflow on both axes.
        left = top = 100
        for i, (node, panel) in enumerate(zip(test.roots, control.roots, strict=True)):
            s, reference = node["style"], panel["style"]
            if (any(s.get(k) != reference.get(k) for k in ("float", "margin-bottom", "margin-right")) or
                    len(node["children"]) != 2 or any(n["children"] or n.get("text") for n in panel["children"])):
                raise ValueError("unexpected overflow reference")
            box, ink = _native(node)
            boxes.append(box)
            floating = s.get("float") == "left"
            right, bottom = px(s.get("margin-right", "0")), px(s.get("margin-bottom", "0"))
            offset = [100 if not i or not floating else 0, right, 100 if not i or floating else 0, bottom]
            layers.append(dict(index=i, ink=ink, level=0, offset=offset, floating=floating, absolute=False))
            expected.extend(frames(panel, left, top))
            if floating:
                left += px(reference["width"]) + right
            else:
                top += px(reference["height"]) + bottom
        return [dict(kind="paint", name=path.name, comparison="native-paint-list-rgb", reference=ref,
                     boxes=boxes, layers=layers, expected=expected)]
    except (ValueError, TypeError, KeyError, ZeroDivisionError):
        return []
