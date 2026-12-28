"""Non-replaced ratio panels: authored dimensions only, not the control's widths."""
import re

from .flows_source import Panel, cascade
from .geometry_text import text_fields
from .position_style import px
from .reference_alignment_source import geometry
from .reference_source import local_pair


class Ratio(Panel):
    def resolve(self):
        css, = self.styles
        body = re.match(r"body\s*\{\s*font:\s*(\d+px/\d+px monospace);\s*margin:\s*(\d+px);\s*\}", css)
        if not body or not self.ahem or self.scripts or self.headings or self.caption:
            raise ValueError("unsupported ratio typography")
        self.font = body[1]
        self.styles = [css[body.end():]]
        cascade(self, 16)
        self.available = 800 - 2*px(body[2])


def read(path, row):
    (ref, _), = row["references"]
    test, control = local_pair(path, row, ref, Ratio)
    test.resolve()
    control.resolve()
    if test.font != control.font or test.available != control.available:
        raise ValueError("different ratio contexts")
    return test, control, ref


def label(node, default):
    if node["children"] or not node.get("text"):
        raise ValueError("expected a single label")
    size, font = node["style"].get("font", default).split()
    em, line = size.split("/")
    return text_fields(node, {"font-size": em, "line-height": line, "font-family": font})


def _native(node, default):
    css = dict(node["style"])
    extras = {}
    if "aspect-ratio" in css:
        n, d = map(int, css.pop("aspect-ratio").split("/"))
        if n <= 0 or d <= 0:
            raise ValueError("nonpositive preferred ratio")
        extras.update(ratio=n/d)
    if css.get("width") in ("fit-content", "max-content"):
        extras["width_" + css.pop("width").replace("-", "_")] = True
    if css.get("border", "").endswith(" solid"):
        css["border"] += " black"
    if css.get("overflow") == "hidden":
        css.pop("overflow")
        extras.update(clip_overflow=True, scrollable_x=True, scrollable_y=True)
    if css.get("float") == "left":
        extras.update(float_left=True)
    if css.get("display") == "inline-block":
        extras.update(inline_block=True)
    if css.get("display") in ("flex", "inline-flex"):
        extras.update(flex=True)
    if "text" in node:
        extras.update(label(node, default))
    if node["children"]:
        extras.update(children=[_native(child, default) for child in node["children"]])
    return dict(geometry(css), **extras)


def native(row, doc):
    css = row["style"]
    children = [_native(child, doc.font) for child in row["children"]]
    if css.get("display") == "flex":
        return dict(width=px(css["width"]), flex=True, children=children)
    if css.get("overflow") != "auto":
        raise ValueError("missing overflow panel")
    return dict(block_host=True, flow_root=True, width=doc.available, clip_overflow=True,
                scrollable_x=True, scrollable_y=True, children=children)
