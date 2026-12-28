"""Ahem line boxes containing inline grids with four kinds of empty items."""
from hashlib import sha256

from . import boxes, cascade, diagram, reference
from .parsing_cases import case
from .reftest_header import DiagramFixture, stylesheet

BASE = "grid-container-baseline-synthesized-00"
REF = "reference/"+BASE+"1-ref.html"
SOURCES = {
    BASE+"1.html": "6b45c19cfc3d31b70c79ad5181a1c8ea112a0a0823dcbf4d98204121befdb7af",
    BASE+"2.html": "9f242cacb69ccbd8193c644eef4b81de94d80a3e2cbee7babf291eff9c56970a",
    BASE+"3.html": "a058284de8b1e689d76298f0a8353d4b840ba5f97616875a571b4a41ca981d9c",
    BASE+"4.html": "06b4d245cd3cc777abcd390b916aad922749a01eec39b54c0c74b9ec80da8091",
    REF: "15336ef6d0284b7d51aa42c15e22b37fcbb761059ec0a8a47aea1dca1effbb41",
}


class Lines(DiagramFixture):
    tags = {"div", "br"}

    def __init__(self, grid, path):
        self.markers = []
        if sha256((grid/path).read_bytes()).hexdigest() != SOURCES.get(path):
            raise ValueError("unreviewed inline box line")
        super().__init__(grid/path, grid)

    def handle_data(self, data):
        if not self.special and not self.stack and data.strip():
            if data != "\nX\n":
                raise ValueError("expected one spaced Ahem marker")
            self.markers.append(len(self.nodes))
        super().handle_data(data)

    def fixture(self):
        return dict(nodes=self.nodes, selector="*", css=stylesheet(self.css), check_wrapper=True)

    def groups(self, styles, step):
        stride = 4*step+2
        if (self.stack or self.special or self.executable or len(self.nodes) != 5*stride-2 or
                self.markers != [stride*i for i in range(5)] or
                any(n["text"] for n in self.nodes)):
            raise ValueError("incomplete synthesis matrix")
        for i in self.markers:
            if i and any(n["tag"] != "br" or n["parent"] != -1 for n in self.nodes[i-2:i]):
                raise ValueError("expected blank line")
            for j in range(i, i+4*step, step):
                n = self.nodes[j]
                if (n["tag"] != "div" or n["parent"] != -1 or not n["space_before"] or
                        step == 2 and (self.nodes[j+1]["parent"] != j or self.nodes[j+1]["tag"] != "div")):
                    raise ValueError("different inline box spacing or structure")
            yield self.nodes[i]["line"], styles[i:i+4*step]


def _grid(root, style):
    if (root.get("display") != "inline-grid" or root.keys()-boxes.GRID-reference.TEXT-{"background-color"} or
            style.keys()-reference.TEXT-reference.BORDER-{"writing-mode", "overflow-x", "overflow-y"} or
            style.get("display") not in (None, "grid", "table", "flex")):
        raise ValueError("unexpected empty box")
    host = dict(template=boxes.template(root), declarations=boxes.declarations(root, {"writing-mode"}))
    diagram.put_color(host, "fill", reference.color(root["background-color"]))
    s = style.copy()
    # Empty boxes have no sideways glyphs. Preserve their physical
    # progressions (including reversed inline direction in sideways-lr).
    if s.get("writing-mode") in ("sideways-rl", "sideways-lr"):
        s["writing-mode"] = s["writing-mode"].replace("sideways", "vertical")
        if s["writing-mode"] == "vertical-lr":
            s["direction"] = "rtl"
    b = boxes.dimensions(s)
    b["declarations"] = boxes.declarations(s, {"writing-mode", "direction"})
    if s.get("display") == "grid":
        b.update(template=boxes.template(s), children=[])
    elif s.get("display") == "flex":
        b["empty_flex"] = True
    elif s.get("display") == "table":
        b.update(fixed_table=True, child_count=0)
    diagram.decorate(dict(tag="div", parent=0, text=""), {k: v for k, v in s.items()
                                                         if k not in ("overflow-x", "overflow-y")}, b, False)
    return host | dict(children=[b])


def _line(styles, em):
    labels = []
    for s in styles:
        if (s.get("display") != "inline-block" or s.get("box-sizing") != "border-box" or
                s.keys()-reference.TEXT-reference.BORDER-{"box-sizing", "width", "height", "background-color"}):
            raise ValueError("expected an empty inline block")
        w, h = (reference.length(s.get(k, "0px")) for k in ("width", "height"))
        if min(w, h) <= 0:
            raise ValueError("indefinite reference size")
        edges = [reference.length(s.get("border-"+k+"-width", "0px")) for k in reference.SIDES]
        labels.append((s, w, h, edges))
    # Inline-block without a line box exports the bottom margin edge.
    baseline = max(.8*em, *(h for _, _, h, _ in labels))
    ink = [[0, baseline-.8*em, em, em, 0, 0, 0]]
    x = em
    for s, w, h, edges in labels:
        x += em
        ink.extend(reference.frame(s, x, baseline-h, w, h, edges))
        x += w
    if x > 784:
        raise ValueError("reference line wraps")
    return ink


def requests(grid, name, ref, browser):
    if ref != REF:
        raise ValueError("unexpected synthesis control")
    src, target = Lines(grid, name), Lines(grid, ref)
    css, other = cascade.computed_styles([src.fixture(), target.fixture()], browser)
    wrap = css[0].pop("wrapper")
    font = wrap[1]
    if (wrap != other[0].pop("wrapper") or wrap[0] != font or font.get("font-family") != "Ahem" or
            font.get("line-height") != font.get("font-size")):
        raise ValueError("different Ahem line contexts")
    em = reference.length(font["font-size"])
    rows = []
    for (line, sheets), (_, control) in zip(src.groups(css, 2), target.groups(other, 1), strict=True):
        marker = boxes.text_run("X", font) | dict(glyph_r=0, glyph_g=0, glyph_b=0)
        grids = [_grid(sheets[k], sheets[k+1]) for k in range(0, len(sheets), 2)]
        template = "display:inline-grid;grid-auto-flow:column;grid-auto-columns:max-content;" \
                   f"align-items:baseline;column-gap:{em}px"
        rows.append(case(line, "reftest", template, "alignment-synthesis", context=dict(em=em),
                         children=[marker, *grids], expected_rectangles=_line(control, em),
                         panel_index=len(rows), reference=ref))
    return rows
