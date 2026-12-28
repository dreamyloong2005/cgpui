"""Read alternating inline-flex labels and their independently formatted controls."""
import re

from .position_source import declarations
from .reference_alignment_source import Alignment, FONT, geometry, run


class Line(Alignment):
    def __init__(self, path, url):
        self.words, self.body = [], {}
        super().__init__(path, url)

    def handle_data(self, data):
        if self.section == "style":
            text = re.sub(r"/\*.*?\*/", "", data, flags=re.S)
            body = re.search(r"\bbody\s*\{([^{}]*)\}", text)
            if body:
                self.body = dict(declarations(body[1]))
                if self.body.keys() - FONT - {"margin"} or self.body.get("margin", "0") != "0":
                    raise ValueError("unknown baseline line style")
                text = text[:body.start()] + text[body.end():]
            text = text.replace("*:nth-child", ":nth-child")
            return super().handle_data(text)
        if not self.section and not self.stack and data.strip() in ("a", "A", "n"):
            self.words.append((len(self.roots), data.strip()))
            return
        super().handle_data(data)

    def handle_starttag(self, tag, attrs):
        if tag == "br" and self.stack and not attrs and len(self.stack[-1]["children"]) == 1:
            self.stack[-1]["line_break"] = True
            return
        super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if (tag == "body" and "baseline-single-item-" in self.url and len(self.stack) == 1
                and self.stack[0]["tag"] == "div" and len(self.stack[0]["children"]) == 2):
            # HTML's implied close for the final box enclosing the positioned run.
            super().handle_endtag("div")
        super().handle_endtag(tag)


def leaf(node, body, family, em):
    if len(node["text"]) != 1 or node["tag"] != "div":
        raise ValueError("expected a single-glyph label")
    style = {k: v for k, v in body.items() if k in FONT}
    style.update(node["style"])
    return run(dict(node, style=style), family, em)


def inputs(test, control, body, family, em, probes):
    css, ref = test["style"], control["style"]
    if (css.get("display") != "inline-flex" or css.get("background") != ref.get("background")
            or ref.get("display") not in ("inline-block", "inline-flex")
            or css.keys() - {"width", "height", "background", "display", "flex-direction",
                             "align-items", "align-content", "flex-wrap"}):
        raise ValueError("not a simple inline flex")
    host = geometry(css)
    host.update(flex=True, children=[])
    labels, visible = {}, {}
    for i, node in enumerate(test["children"]):
        style = node["style"]
        if (style.keys() - FONT - {"height", "width", "visibility", "align-self", "order", "padding-bottom"}
                or style.get("visibility") not in (None, "hidden")):
            raise ValueError("unknown flex label style")
        fields = leaf(node, body, family, em)
        child = geometry({k: v for k, v in style.items() if k != "visibility"})
        host["children"].append(dict(child, **fields))
        if "visibility" not in style:
            if node["text"] in visible:
                raise ValueError("ambiguous glyph identity")
            visible[node["text"]] = i
            labels[node["text"]] = fields
    rows = control["children"] if ref["display"] == "inline-flex" else [control]
    groups = []
    for row in rows:
        cells = []
        for node in row["children"]:
            fields = leaf(node, body, family, em)
            name = node["text"]
            if fields != labels.pop(name):
                raise ValueError("different glyph inputs")
            probes.append(dict(measure_text=True, measure_baseline=True, **fields))
            cells.append((visible.pop(name), node["style"]))
        groups.append((row["style"], cells))
    if visible:
        raise ValueError("missing visible glyph")
    return host, dict(css=ref, groups=groups, split=bool(control.get("line_break")),
                      count=len(test["children"]))
