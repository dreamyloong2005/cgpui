"""Percentage descendant of an HTML button's anonymous flex item."""
from grid_wpt_support import cascade
from .geometry_boxes import native_box
from .square_boxes import color
from .square_source import Source


class Page(Source):
    missing = None

    def sheet(self, href):
        if (href == "resources/flexbox.css" and self.path.parent == self.grid
                and not (self.grid / href).exists()):
            self.missing = href  # 404 in this revision, not support/flexbox.css.
            return
        raise ValueError("unexpected external button sheet")

    def panel(self, links):
        if (self.refs != links or self.stack or self.executable or self.loose_text or self.document_attrs or
                not self.doctype or bool(links) != bool(self.missing)):
            raise ValueError("unexpected button document")
        tags = ["p"] + (["div", "div"] if links else []) + ["button", "div"]
        parents = [-1, -1] + list(range(1, len(tags)-1))
        if ([(n["tag"], n["parent"]) for n in self.nodes] != list(zip(tags, parents)) or
                any(n["text"].strip() for n in self.nodes[1:])):
            raise ValueError("expected one empty button descendant")
        return dict(nodes=self.nodes, css="\n".join(self.css), selector="*", check_wrapper=True)


def _button(doc, styles):
    node, child = doc.nodes[-2:]
    css, content = styles[-2:]
    if (css["display"] != "inline-block" or css["box-sizing"] != "border-box" or
            not content.get("height", "").endswith("%") or not content.get("background-color")):
        raise ValueError("unexpected button content")
    # The HTML control owns the CSS dimensions and its UA anonymous flex
    # formatting context stretches the anonymous item around the content.
    b = native_box(node, dict(css, display="flex"), {}, True)
    b.update(inline_block=True, children=[dict(children=[native_box(child, content, {}, False)])])
    return b


def read(path, links, target, browser):
    test, control = Page(path, path.parent), Page(target, path.parent)
    css, ref = cascade.computed_styles([test.panel(links), control.panel([])], browser)
    if (css[0] != ref[0] or test.nodes[0]["text"] != control.nodes[0]["text"] or
            dict(css[-2], height=ref[-2]["height"]) != ref[-2] or css[-1] != ref[-1] or
            css[1].keys() - {"width", "height", "selected"} or css[2].keys() - {"height", "selected"}):
        raise ValueError("mismatched button appearance, caption or ancestors")
    root = native_box(test.nodes[1], css[1], {}, True)
    parent = native_box(test.nodes[2], css[2], css[1], False)
    parent.update(children=[_button(test, css)])
    root.update(flow_root=True, block_host=True, children=[parent])
    other = dict(flow_root=True, block_host=True, width=784, children=[_button(control, ref)])
    brushes = [[color(s[-2]["background-color"]), color(s[-2].get("border-left-color", "rgb(0, 0, 0)")),
                color(s[-1]["background-color"])] for s in (css, ref)]
    return dict(boxes=[root, other], missing_stylesheet=test.missing,
                surface=dict(document_item="button", brushes=brushes))


def compare(case, results):
    (_, _, *subject), (_, *control) = results
    button, anonymous, descendant = control
    if any(min(frame[2:]) <= 0 for frame in control) or anonymous[3] != descendant[3] or button[3] <= anonymous[3]:
        raise ValueError("unresolved button percentage or lost UA edges")
    return dict(status="passed" if subject == control else "failed", actual=subject, reference_bounds=control)
