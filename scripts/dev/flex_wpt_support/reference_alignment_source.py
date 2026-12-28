"""Common source reader for WPT align-self diagrams and inline baseline runs."""
import re

from .flows_source import Panel, cascade
from .geometry_text import text_fields
from .position_style import dimensions, edges, px
from .reference_blocks import fuzzy_limits
from .reference_source import local_pair

FONT = {"font", "font-size", "font-family", "line-height"}
EDGES = {"border", "border-style", "border-width", "border-bottom-width", "margin", "padding",
         "margin-top", "margin-bottom", "margin-left", "margin-right", "padding-top",
         "padding-bottom", "padding-right", "width", "height", "min-height"}


class Alignment(Panel):
    def __init__(self, path, url):
        self.breaks = []
        super().__init__(path, url)
        if url.endswith(".xhtml"):
            self.styles = [re.sub(r"<!--.*?-->", "", css, flags=re.S) for css in self.styles]
        if self.caption or self.headings or self.scripts:
            raise ValueError("unexpected caption or mutation")

    def handle_startendtag(self, tag, attrs):
        if tag == "br":
            if not self.stack and dict(attrs) in ({}, {"style": "clear: both"}):
                self.breaks.append((len(self.roots), attrs))
                return
            return self.handle_starttag(tag, attrs)
        super().handle_startendtag(tag, attrs)

    def handle_data(self, data):
        if self.stack and data.strip() and re.fullmatch(r"[\w ()-]+", data.strip()):
            node = self.stack[-1]
            if node.get("text") and not node["text"].endswith("\0"):
                raise ValueError("unexpected text mixture")
            node["text"] = node.get("text", "") + data.strip()
            return
        super().handle_data(data)


def pair(path, row, ref, em, reader=Alignment):
    variant, = row["variants"]
    fuzzy = fuzzy_limits(variant["metadata"])
    if fuzzy and any(low != 0 or high < 0 for low, high in fuzzy):
        raise ValueError("unexpected nonzero minimum fuzzy metadata")
    # These are strict geometry checks. Pixel allowances never relax box comparisons.
    test, control = local_pair(path, dict(row, variants=[dict(variant, metadata={})]), ref, reader)
    if test.breaks != control.breaks or control.ahem != test.ahem:
        raise ValueError("mismatched line breaks or typeface")
    for doc in (test, control):
        cascade(doc, em)
    return test, control, fuzzy


def run(node, family, em):
    if node["children"] or not node.get("text"):
        raise ValueError("expected a text leaf")
    css = node["style"]
    font = {"font-family": family, "font-size": f"{em}px"}
    if "font" in css:
        size, face = css["font"].split()
        if face not in ("sans-serif", "serif", "Ahem"):
            raise ValueError("unknown font shorthand")
        font.update({"font-family": family if face == "serif" else face, "font-size": size})
    font.update({k: v for k, v in css.items() if k in FONT | {"writing-mode"}})
    return text_fields(dict(text=node["text"]), font)


def geometry(css, child=True):
    props = {k: v for k, v in css.items() if k not in FONT | {"border", "border-width", "border-style",
                                                               "border-bottom-width", "background"}}
    if props.get("display") == "inline-flex":
        props["display"] = "inline flex"
    box, _ = dimensions(props, child=child)
    if "border" in css:
        size, kind, _ = css["border"].split()
        if kind not in ("dashed", "solid", "dotted"):
            raise ValueError("unknown border style")
    else:
        size = "0"
    if "border-style" in css and css["border-style"] != "dotted":
        raise ValueError("unknown edge style")
    box.update(edges({"border": css.get("border-width", size)}, "border"))
    if "border-bottom-width" in css:
        box["border_bottom"] = px(css["border-bottom-width"])
    return box


def extent(box, side):
    return box["padding_" + side] + box["border_" + side]


def metrics(measurements):
    for group in measurements:
        (x, baseline, width, height), = group
        if x or width <= 0 or height <= 0 or baseline < 0:
            raise ValueError("invalid standalone label")
        yield baseline, width, height
