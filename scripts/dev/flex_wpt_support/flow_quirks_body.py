"""The quirks-mode body has a minimum block size from the viewport."""
import re

from .geometry_dimensions import pixels
from .position_source import declarations
from .reference_labels import label
from .reference_pixels import compare_ink, WIDTH, HEIGHT
from .square_source import Source


class Quirks(Source):
    def handle_decl(self, decl):
        self.quirks = decl.strip().lower() == "doctype quirks"

    def handle_data(self, data):
        if not self.special and data.strip():
            self.words.append(" ".join(data.split()))
        super().handle_data(data)

    def __init__(self, path, links):
        self.words, self.quirks = [], False
        super().__init__(path, path.parent)
        if not self.quirks or self.refs != links or self.nodes or self.executable or self.document_attrs:
            raise ValueError("not a lone quirks body")
        self.text, = self.words
        css, = self.css
        m = re.fullmatch(r"\s*html\s*\{([^{}]+)\}\s*body\s*\{([^{}]+)\}\s*", css)
        if not m:
            raise ValueError("expected just html and body rules")
        html, body = (dict(declarations(rule)) for rule in m.groups())
        self.mode = body.pop("display")
        for props in (html, body):
            if props.keys() != {"padding", "margin", "background-color"} or pixels(props["padding"]):
                raise ValueError("unsupported root box")
        self.outer, self.margins = [[pixels(v) for v in p["margin"].split()] for p in (html, body)]
        palette = {"green": 0x008000, "yellow": 0xFFFF00}
        self.back, self.fill = [palette[p["background-color"]] for p in (html, body)]


def read(path, links, target, browser):
    test, ref = Quirks(path, links), Quirks(target, [])
    if test.text != ref.text or (test.mode, ref.mode) != ("flex", "block"):
        raise ValueError("unexpected body label or display")
    t, r, b, l = test.outer
    mt, mr, mb, ml = test.margins
    run = dict(label(test.text, {}, browser), text_anonymous=True)
    body = dict(flex=True, style="display:flex", children=[run], available_width=WIDTH-l-r,
                margin_left=ml, margin_top=mt, margin_right=mr, margin_bottom=mb,
                min_height=HEIGHT-t-b-mt-mb)
    # The ordinary block stretches between the control's own margins.
    y, right, bottom, x = [h+v for h, v in zip(ref.outer, ref.margins, strict=True)]
    expected = [[0, 0, WIDTH, HEIGHT, ref.back], [x, y, WIDTH-x-right, HEIGHT-y-bottom, ref.fill]]
    probe = dict(label(ref.text, {}, browser), measure_text=True, text_label=True)
    return dict(boxes=[body, probe], expected=expected, origin=[l+ml, t+mt], colors=[test.back, test.fill],
                text=test.text, surface=dict(document_item="quirks"))


def compare(case, results):
    ((_, _, w, h), (dx, dy, rw, rh)), ((_, _, width, height),) = results
    x, y = case["origin"]
    back, fill = case["colors"]
    ink = [[0, 0, WIDTH, HEIGHT, back], [x, y, w, h, fill]]
    verdict = compare_ink(case, ink)
    rx, ry, room = case["expected"][1][:3]
    if width <= 0 or height <= 0 or width > room or height > h:
        raise ValueError("control label wraps or overflows")
    # Stretch changes the item's block size but not the first-line ink.
    if [x+dx, y+dy] != [rx, ry] or abs(rw-width) > 1/64 or rh < height:
        verdict.update(status="failed", reason="different quirks body text")
    return dict(verdict, bounds=results)
