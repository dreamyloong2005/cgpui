"""One native text line with a nested editor or retained inline-flex item."""
import re

from grid_wpt_support import cascade
from . import flow_inline_resize
from .geometry_boxes import native_box
from .reference_labels import label
from .square_boxes import color
from .square_source import Source


class Line(Source):
    def __init__(self, path, links, resize):
        self.words = []
        super().__init__(path, path.parent)
        if (self.refs != links or self.stack or not self.doctype or not self.nodes or
                self.executable != resize or self.document_attrs.get("html") or
                not resize and self.document_attrs.get("body")):
            raise ValueError("unexpected inline document or event")
        css, = self.css
        if re.search(r"@|\\|url\(|::|:before|:after|(?:^|[;{])\s*content\s*:", css, re.I):
            raise ValueError("unexpected inline CSS")
        self.panel = dict(nodes=self.nodes, css=css, selector="*", check_wrapper=True)

    def sheet(self, href):
        raise ValueError("external inline styles")

    def handle_data(self, data):
        if not self.stack and not self.special and data.strip():
            if self.nodes or not data[-1].isspace():
                raise ValueError("expected a trailing gap before the inline-block")
            self.words.append(data.strip())
        super().handle_data(data)


def _nested(doc, styles, browser):
    prefix, = doc.words
    if (not re.fullmatch("[A-Za-z]+", prefix) or styles[0].get("display") != "inline-block" or
            styles[0].keys() - {"display", "wrapper", "selected"} or
            any(n["text"].strip() or n["parent"] != i-1 for i, n in enumerate(doc.nodes)) or
            any(s.get("display") != "flex" for s in styles[1:-1])):
        raise ValueError("not a single text field in nested flex containers")
    run = label(prefix, {}, browser)
    run["text_char_" + str(len(prefix))] = 32
    line = dict(block_host=True, inline_em=run["text_em"], available_width=784, children=[run])
    parent = line
    for i, (node, s) in enumerate(zip(doc.nodes, styles, strict=True)):
        leaf = i == len(styles) - 1
        if node["tag"] != ("input" if leaf else "div"):
            raise ValueError("unexpected inline atom")
        child = native_box(node, s, styles[i-1] if i else {}, False)
        if leaf:
            if "editor_em" not in child or node["attrs"]["type"] != "text":
                raise ValueError("not a single-line input")
            child["editor_centered"] = True
        parent.setdefault("children", []).append(child)
        parent = child
    return line


def read(path, links, target, browser):
    resize = path.stem == "dynamic-isize-change-001"
    test, ref = Line(path, links, resize), Line(target, [], False)
    docs = [test.panel, ref.panel]
    if resize:
        docs.insert(1, flow_inline_resize.change(test))
    styles = cascade.computed_styles(docs, browser)
    if any(s[0]["wrapper"] != [{}, {}] for s in styles):
        raise ValueError("unexpected inline page offsets")
    if resize:
        if test.words or ref.words:
            raise ValueError("extra document text")
        return flow_inline_resize.build(docs, styles)
    actual, other = styles
    if (len(actual) != 4 or len(other) != 3 or actual[2:] != other[1:] or
            test.words != ref.words or test.nodes[-1]["attrs"] != ref.nodes[-1]["attrs"]):
        raise ValueError("different controls or line labels")
    boxes = [_nested(d, s, browser) for d, s in zip((test, ref), styles, strict=True)]
    brushes = [[color(s[-1]["background-color"]), color(s[-1]["border-left-color"])] for s in (actual, other)]
    return dict(boxes=boxes, prefix=test.words[0], value=test.nodes[-1]["attrs"]["value"],
                surface=dict(document_item="editor", brushes=brushes))


def compare(case, results):
    (line, word, outer, extra, flex, field), control = results
    observed = [line, word, outer, flex, field]
    same = all(abs(x-y) <= 1/64 for a, b in zip(observed, control, strict=True)
               for x, y in zip(a, b, strict=True))
    if (min(field[2:] + word[2:]) <= 0 or extra != flex or field[3] != flex[3] or
            not field[1] < word[1] < field[1] + field[3] - word[3]):
        raise ValueError("missing stretch or baseline inside the input")
    return dict(status="passed" if same else "failed", bounds=results)
