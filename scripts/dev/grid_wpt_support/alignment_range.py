"""Range controls: automatic Grid sizing vs explicit CSS border-box sizes."""
from hashlib import sha256

from . import boxes, cascade, diagram, protocol
from .parsing_cases import case
from .reftest_header import DiagramFixture, stylesheet

NAME = "alignment/grid-self-alignment-stretch-input-range.html"
REF = NAME.replace(".html", "-ref.html")
SOURCES = {NAME: "6a4a4b85d8c69b341440c0d84c8490dad129729b709a7ee22329a0b3a66580c6",
           REF: "f58e6b00596037c02491bc2ad6084e104ea8383b6d156030fe9f2c27bf858b04"}


class RangeDocument(DiagramFixture):
    tags = {"div", "input", "br"}

    def handle_starttag(self, tag, attrs):
        super().handle_starttag(tag, attrs)
        if tag == "input":
            if dict(attrs).get("type") != "range" or dict(attrs).keys()-{"type", "style"}:
                raise ValueError("expected default range control")
            self.nodes[-1]["attrs"]["type"] = "range"


def _source(grid, name):
    path = grid / name
    if sha256(path.read_bytes()).hexdigest() != SOURCES.get(name):
        raise ValueError("unreviewed range or appearance rules")
    doc = RangeDocument(path, grid)
    if doc.executable or doc.special or doc.stack or doc.loose_text:
        raise ValueError("unexpected range panel content")
    return dict(selector="*", css=stylesheet(doc.css), nodes=doc.nodes, check_wrapper=True)


def _panel(line, root, entry, plain):
    ctx = boxes.root_box(root, {})
    diagram.stroke(ctx, root, True)
    item = boxes.dimensions(entry) | dict(range_input=True, range_plain=plain)
    return case(line, "reftest", boxes.template(root), "grid-panel", context=ctx, children=[item])


def requests(grid, ref, browser):
    if ref != REF:
        raise ValueError("unexpected range control reference")
    a, b = [_source(grid, path) for path in (NAME, ref)]
    test, match = cascade.computed_styles([a, b], browser)
    if test[0].pop("wrapper") != match[0].pop("wrapper"):
        raise ValueError("different range panel line contexts")
    rows = []
    for i, (n, r, s, t) in enumerate(zip(a["nodes"], b["nodes"], test, match, strict=True)):
        if (n["tag"], n["parent"], n["attrs"], n["text"]) != (r["tag"], r["parent"], r["attrs"], r["text"]):
            raise ValueError("different range panel trees")
        if n["tag"] != "input":
            if s != t:
                raise ValueError("different range panel tracks or struts")
            continue
        if (n["parent"] != i-1 or test[i-1].get("display") != "inline-grid" or
                s.keys() & {"width", "height"} or not {"width", "height"} <= t.keys() or
                t.get("box-sizing") != "border-box" or
                s != {k: v for k, v in t.items() if k not in ("width", "height", "box-sizing")}):
            raise ValueError("missing automatic or explicit range dimensions")
        parent = a["nodes"][i-1]["parent"]
        plain = parent >= 0 and a["nodes"][parent]["attrs"].get("class") == "none"
        row = _panel(n["line"], test[i-1], s, plain)
        target = _panel(r["line"], match[i-1], t, plain)
        if protocol.request(0, row) == protocol.request(0, target):
            raise ValueError("indistinguishable range sizing modes")
        rows.append(row | dict(reference=ref, reference_case=target, compare_baseline=True, panel_index=len(rows)))
    if len(rows) != 8:
        raise ValueError("incomplete control panels")
    return rows
