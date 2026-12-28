"""Shrink-wrapped panels vs same-style nested blocks, including the innermost box."""
import re

from .flows_source import Panel, cascade
from .position_style import dimensions
from .reference_content_ink import brushes
from .reference_source import local_pair

TARGET = re.compile(r"flexbox-writing-mode-016\.html")


class Blocks(Panel):
    def handle_starttag(self, tag, attrs):
        if tag == "br" and not self.stack and not attrs:
            self.roots.append(dict(tag="br", attrs={}, children=[]))
        else:
            super().handle_starttag(tag, attrs)


def _read(path, url):
    doc = Blocks(path, url)
    if doc.scripts or doc.caption or doc.headings or doc.ahem:
        raise ValueError("unexpected content in nested blocks")
    cascade(doc, 16)
    return doc


def _chain(host):
    item, = host["children"]
    leaf, = item["children"]
    if leaf["children"] or any(n["tag"] != "div" or n.get("text") for n in (host, item, leaf)):
        raise ValueError("expected a single chain of blocks")
    return [n["style"] for n in (host, item, leaf)]


def _box(style, child=False):
    return dimensions({k: v for k, v in style.items() if k != "background"}, child=child)[0]


def _subject(styles):
    outer, item, leaf = styles
    if outer["display"] != "flex" or outer["float"] != "left":
        raise ValueError("expected a floated flex host")
    child = dict(_box(item, True), children=[_box(leaf, True)])
    return dict(_box(outer), shrink_to_fit=True, children=[child])


def _control(styles):
    outer, item, leaf = map(_box, styles)
    if styles[0]["display"] != "block" or "width" in outer or "height" in outer:
        raise ValueError("expected a floated auto-sized block")
    x, y = outer["border_left"], outer["border_top"]
    w = item["width"] + item["border_left"] + item["border_right"] + item["padding_left"] + item["padding_right"]
    h = item["height"] + item["border_top"] + item["border_bottom"] + item["padding_top"] + item["padding_bottom"]
    width = leaf["width"] + leaf["border_left"] + leaf["border_right"]
    height = leaf["height"] + leaf["border_top"] + leaf["border_bottom"]
    mode, rtl = styles[1]["writing-mode"], styles[1]["direction"] == "rtl"
    dx = x + item["border_left"] + item["padding_left"]
    dy = y + item["border_top"] + item["padding_top"]
    if mode == "vertical-rl" or mode == "horizontal-tb" and rtl:
        dx += item["width"] - width
    if mode != "horizontal-tb" and rtl:
        dy += item["height"] - height
    return [[0, 0, x + w + outer["border_right"], y + h + outer["border_bottom"]],
            [x, y, w, h], [dx, dy, width, height]]


def collect(path, row, ref):
    try:
        test, target = local_pair(path, row, ref, _read)
        boxes, expected, subjects, controls = [], [], [], []
        for host, control in zip(test.roots, target.roots, strict=True):
            if host["tag"] == control["tag"] == "br" and host["style"] == control["style"] == {"clear": "both"}:
                continue
            a, b = _chain(host), _chain(control)
            if a[1:] != b[1:] or a[0] != {**b[0], "display": "flex", "flex-direction": "row"}:
                raise ValueError("mismatched nested block appearance")
            boxes.append(_subject(a))
            expected.append(_control(b))
            subjects.append(brushes(host))
            controls.append(brushes(control))
        if not boxes:
            return []
        return [dict(kind="reftest", name=path.name, reference=ref, comparison="nested-block-border-boxes",
                     boxes=boxes, expected=expected, surface=dict(basis=subjects), basis_controls=controls)]
    except (ValueError, KeyError, TypeError):
        return []
