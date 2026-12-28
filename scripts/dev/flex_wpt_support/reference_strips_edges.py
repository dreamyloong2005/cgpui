"""Percent and auto edges vs references with explicit margin/padding lengths."""
from .position_style import SIDES, px
from .reference_strips_source import geometry


def _box(item, test):
    s = dict(item["style"])
    if s.get("border") not in ("0", None) or s.get("flex") not in ("none", None):
        raise ValueError("non-fixed control item")
    fields = {}
    if test:
        for key in ("padding", "margin"):
            if "%" in s.get(key, ""):
                for side, val in zip(SIDES, s.pop(key).split(), strict=True):
                    if not val.endswith("%"):
                        raise ValueError("mixed percentage edges")
                    fields[f"{key}_percent_{side}"] = int(val[:-1])
    box, visual, margins = geometry(dict(item, style=s, children=[]))
    if not test and "auto" in margins.values():
        raise ValueError("auto edge in explicit reference")
    box.update(fields)
    fill = None
    if item["children"]:
        child, = item["children"]
        style = child["style"]
        if (style.keys() - {"width", "height", "border", "background"} or style.get("width") != "100%"
                or style.get("border", "0") != "0" or child["children"]):
            raise ValueError("unsupported content filler")
        fill = style["background"]
        box["children"] = [dict(width_percent=100, height=px(style["height"]))]
    return box, [visual, fill]


def _subject(host, test):
    style = dict(host["style"])
    align = style.pop("align-items", "stretch")
    if style.get("display") != "flex" or align not in ("stretch", "flex-end"):
        raise ValueError("unexpected fixed row")
    box, visual, margins = geometry(dict(host, style=style), root=True)
    if align != "stretch":
        box["style"] = "align-items:" + align
    colors, children = [], []
    for child in host["children"]:
        item, appearance = _box(child, test)
        children.append(item)
        colors.append(appearance)
    return dict(box, children=children), [visual, margins, colors], align


def _frames(box, align):
    left, top = box["border_left"], box["border_top"]
    height = box.get("height", 0)
    ink = []
    for item in box["children"]:
        w = item["width"] + item["padding_left"] + item["padding_right"]
        h = item["height"] + item["padding_top"] + item["padding_bottom"]
        if "height" not in box:
            height = max(height, h + item["margin_top"] + item["margin_bottom"])
        x = left + item["margin_left"]
        y = top + (height - h - item["margin_bottom"] if align == "flex-end" else item["margin_top"])
        ink.append([x, y, w, h])
        if "children" in item:
            fill, = item["children"]
            ink.append([x + item["padding_left"], y + item["padding_top"], item["width"], fill["height"]])
        left = x + w + item["margin_right"]
    if left > box["width"] + box["border_left"]:
        raise ValueError("reference would require shrinkage")
    return [[0, 0, box["width"] + box["border_left"] + box["border_right"],
             height + box["border_top"] + box["border_bottom"]], *ink]


def edged(host, target):
    box, appearance, align = _subject(host, True)
    fixed, control, expected_align = _subject(target, False)
    if appearance != control or align != expected_align:
        raise ValueError("different edge controls")
    return box, appearance, _frames(fixed, expected_align)
