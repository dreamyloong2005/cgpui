"""Independent line and color constraints for space-separated and wrapped panels."""
from grid_wpt_support.cascade import computed_styles

from .geometry_boxes import native_box, pixels
from .geometry_text import text_fields
from .generated_text_panels import colored
from .reference_blocks import BODY_WIDTH
from .reference_labels import defaults
from .square_source import Source


class Page(Source):
    lead = ""

    def handle_data(self, data):
        if not self.stack and not self.special and data.strip():
            if self.nodes:
                raise ValueError("unexpected trailing caption")
            self.lead += data
            return
        super().handle_data(data)

    def fixture(self):
        if self.stack or self.executable or self.scripts or any(self.document_attrs.values()):
            raise ValueError("not a static diagram")
        return dict(nodes=self.nodes, css="\n".join(self.css), selector="*", check_wrapper=True)


def _row(a, b, test, target, family):
    src, dst = test[1], target[1]
    if (test[0] != target[0] or dst.get("text-align") != "right" or dst.get("display") != "inline-block"
            or src.get("display") != "flex" or any(src.get(k) != dst.get(k) for k in (
                "width", "height", "background-color"))):
        raise ValueError("expected a right-aligned inline-block control")
    parent = a.nodes[1]
    box = native_box(dict(parent, text=""), src, {}, True)
    box["children"] = []
    items = []
    for doc, separator in [(a, "\xa0"), (b, "")]:
        n = doc.nodes[1]
        cuts = [0, *n["offsets"], len(n["text"])]
        runs = [n["text"][m:k] for m, k in zip(cuts, cuts[1:])]
        if (len(cuts) != len(doc.nodes) or any(r.strip(" \t\r\n") != separator or not r for r in runs[1:-1])
                or runs[0].strip(" \t\r\n") or runs[-1].strip(" \t\r\n")):
            raise ValueError("unexpected anonymous run")
    space = text_fields(dict(text=" ", default_family=family, anonymous_run=True), {})
    for i, (x, y, s, t) in enumerate(zip(a.nodes[2:], b.nodes[2:], test[2:], target[2:], strict=True)):
        if (x["parent"] != 1 or y["parent"] != 1 or x["text"] != y["text"] or not x["text"]
                or dict(s, display="inline-block", **{"text-align": "left"}) != t):
            raise ValueError("different label or inline style")
        if i:
            box["children"].append(dict(space))
        box["children"].append(native_box(x, s, src, False))
        items.append([pixels(t["width"]), pixels(t["height"])])
    plan = dict(side="right", items=items, width=pixels(dst["width"]), height=pixels(dst["height"]))
    return dict(boxes=[box, dict(space, measure_text=True)], expected=[plan], **colored(a, b, test, target, 1))


def build(path, row, ref, browser):
    base = "/css/css-flexbox/reference/"
    if not ref.startswith(base) or "/" in ref[len(base):] or any(v["metadata"] for v in row["variants"]):
        raise ValueError("not a simple reference")
    a, b = Page(path, path.parent), Page(path.parent / "reference" / ref[len(base):], path.parent)
    test, target = computed_styles([a.fixture(), b.fixture()], browser)
    if (a.refs != [[ref, "=="]] or b.refs or " ".join(a.lead.split()) != " ".join(b.lead.split())
            or any(side[0].get("wrapper") != [{}, {}] for side in (test, target))):
        raise ValueError("different wrappers or control")
    if not a.lead:
        if a.nodes[0]["tag"] != b.nodes[0]["tag"] or a.nodes[0]["text"] != b.nodes[0]["text"]:
            raise ValueError("different captions")
        return _row(a, b, test, target, defaults(browser)[0])
    control, = target
    if (control.keys() - {"wrapper", "height", "selected", "background-color"} or b.nodes[0]["text"].strip()
            or test[0].get("display") != "flex" or test[0].get("background-color") != control["background-color"]):
        raise ValueError("expected plain color and height")
    box = native_box(a.nodes[0], test[0], {}, True)
    box.update(available_width=BODY_WIDTH, children=[])
    probes = []
    for node, style in zip(a.nodes[1:], test[1:], strict=True):
        style = {k: v for k, v in style.items() if not (k.startswith("border-") and k.endswith("-color"))}
        if (node["parent"] != 0 or style.get("color") != control["background-color"]
                or style.keys() - {"flex-shrink", "flex-basis", "line-height", "color", "selected"}
                or not node["text"].isalnum()):
            raise ValueError("different color or run")
        box["children"].append(native_box(node, style, test[0], False))
        probes.append(dict(text_fields(node, style), measure_text=True))
    return dict(boxes=[box, *probes], expected=[dict(side="solid", width=BODY_WIDTH, height=pixels(control["height"]))],
                **colored(a, b, test, target, 0))
