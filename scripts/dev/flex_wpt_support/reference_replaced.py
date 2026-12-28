"""Definite-sized empty controls, canvas and PNG items with anonymous text."""
import re
from . import replaced_styles

from .geometry_bitmap import png_dimensions
from .geometry_text import text_fields
from .reference_labels import label
from .reference_replaced_flow import control
from .reference_source import local_pair
from .reference_strips_source import StripSource, geometry, read

ELEMENTS = {"canvas", "img", "video", "iframe", "textarea", "fieldset"}
TARGET = re.compile(r"flexbox-basic-(?:canvas|img|iframe|video|textarea|fieldset)-(?:horiz|vert)-001v?\.xhtml")


class Replaced(StripSource):
    def handle_startendtag(self, tag, attrs):
        if tag not in ELEMENTS:
            return super().handle_startendtag(tag, attrs)
        data = dict(attrs)
        src = data.pop("src", None)
        if (data.keys() - {"style"} or not self.stack
                or (src != "support/solidblue.png" if tag == "img" else src is not None)):
            raise ValueError("unsupported replaced source")
        self.handle_starttag("item", list(data.items()))
        self.stack[-1].update(asset=src or tag)
        self.handle_endtag("item")

    def handle_data(self, data):
        if self.section == "style":
            data = re.sub(r"\b(?:canvas|img|iframe|video|textarea|fieldset)(?=\s*\{)", "item", data)
        elif self.stack and data.strip():
            if self.stack[-1]["children"] or "text" in self.stack[-1]:
                raise ValueError("unexpected text after an image")
            self.stack[-1]["text"] = " ".join(data.split())
            return
        super().handle_data(data)


def _native(host, folder, browser):
    s = dict(host["style"])
    font = s.pop("font", None)
    if s.get("display") != "flex" or font not in (None, "8px monospace"):
        raise ValueError("unexpected source font or display")
    box, _, _ = geometry(dict(host, style=s), root=True)
    children = []
    if text := host.get("text"):
        if font:
            fields = text_fields(dict(text=text), {"font-family": "monospace", "font-size": "8px"})
        else:
            fields = label(text, s, browser)
        children.append(fields)
    for item in host["children"]:
        style = dict(item["style"])
        if style.pop("border-radius", "0") != "0":
            raise ValueError("unsupported rounded control")
        child, _, _ = geometry(dict(item, style=style))
        if item["asset"] in ("canvas", "video", "iframe"):
            # Default HTML dimensions of an empty replaced element.
            child.update(image_width=300, image_height=150)
        elif item["asset"] in ("textarea", "fieldset"):
            # With no text, native appearance, legend or intrinsic minimum
            # participating, these exercise only definite CSS box metrics.
            axis = "height" if s.get("flex-direction") == "column" else "width"
            if (not {"width", "height"} <= child.keys() or child.get("min_" + axis, -1) < 0
                    or style.get("padding") != "0" or style.get("margin") != "0"):
                raise ValueError("control requires intrinsic sizing")
        else:
            child.update(png_dimensions(folder / item["asset"]))
        children.append(child)
    return dict(box, children=children)


def collect(path, row, ref, browser):
    try:
        test, target = local_pair(path, row, ref, lambda file, url: read(file, url, Replaced))
        if test.origin != target.origin:
            return []
        boxes, expected, subjects, controls = [], [], [], []
        for host, other in zip(test.roots, target.roots, strict=True):
            boxes.append(_native(host, path.parent, browser))
            expected.append(control(other, host))
            subjects.append(replaced_styles.basic(path.parent, host))
            controls.append(replaced_styles.basic(path.parent, other))
        return [dict(kind="reftest", name=path.name, reference=ref, comparison="snapped-replaced-edges",
                     boxes=boxes, expected=expected, surface=dict(replaced=subjects), replaced_controls=controls)]
    except (ValueError, TypeError, KeyError):
        return []
