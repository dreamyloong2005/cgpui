"""Orthogonal Ahem flex items tested against independent block/float geometry."""
import re

from .flows_source import Panel, cascade
from .geometry_text import text_fields
from .position_style import dimensions
from .reference_source import Diagram, local_pair
from .reference_writing_flow import reference
from .writing_ink_source import describe

TARGET = re.compile(r"flexbox-writing-mode-(?:01[0-5]|s(?:lr|rl)-row-mix)\.html")


class Writing(Panel):
    def handle_starttag(self, tag, attrs):
        if tag == "nocollapse" and not attrs:
            super().handle_starttag("div", attrs)
            self.stack[-1]["tag"] = tag
        else:
            super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag == "nocollapse" and self.stack and self.stack[-1]["tag"] == tag:
            Diagram.handle_endtag(self, "div")
        else:
            super().handle_endtag(tag)


def _read(path, url):
    doc = Writing(path, url)
    if doc.scripts or doc.caption or doc.headings or not doc.ahem:
        raise ValueError("expected inert Ahem panels")
    # em is only used for identical external margins between panels. Font
    # sizes, borders, padding and dimensions inside the panels are all px.
    cascade(doc, 16)
    return doc


def _native(host, controls):
    if host["style"]["display"] != "flex":
        raise ValueError("missing writing-mode flex host")
    outer, _ = dimensions(host["style"])
    children = []
    for node, target in zip(host["children"], controls, strict=True):
        s = dict(node["style"])
        ref = {k: v for k, v in target["style"].items() if k not in ("float", "width", "height")}
        if (node["tag"] != "span" or target["tag"] != "span" or node["children"] or target["children"]
                or node["text"] != target["text"] or s != ref or s["display"] != "block"
                or s.keys() != {"display", "background", "margin", "font", "inline-size", "border",
                                "direction", "writing-mode"}):
            raise ValueError("mismatched writing-mode item")
        font, family = s.pop("font").split()
        s.pop("background")
        mode = s["writing-mode"]
        s["width" if mode == "horizontal-tb" else "height"] = s.pop("inline-size")
        child, _ = dimensions(s, child=True)
        child.update(text_fields(node, {"font-size": font, "font-family": family, "writing-mode": mode}))
        children.append(child)
    return dict(outer, children=children)


def collect(path, row, ref):
    try:
        test, target = local_pair(path, row, ref, _read)
        boxes, expected = [], []
        panels, controls = [], []
        for host, control in zip(test.roots, target.roots, strict=True):
            for key in ("margin-bottom", "float", "border", "padding"):
                if host["style"].get(key) != control["style"].get(key):
                    raise ValueError("different writing-mode host appearance")
            items, frames = reference(control)
            boxes.append(_native(host, items))
            expected.append(frames)
            panels.append(describe(host, host["children"]))
            controls.append(describe(control, items))
        return [dict(kind="reftest", name=path.name, reference=ref, comparison="fixed-control-border-boxes",
                     boxes=boxes, expected=expected, surface=dict(writing=panels), writing_controls=controls)]
    except (ValueError, KeyError, TypeError):
        return []
