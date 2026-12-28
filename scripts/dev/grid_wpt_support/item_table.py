"""A two-cell auto table, either a direct Grid item or inside an ordinary block."""
from hashlib import sha256

from . import boxes, cascade, diagram, reference, viewport
from .parsing_cases import case
from .reftest_header import DiagramFixture, caption

_BASE = "table-with-infinite-max-intrinsic-width.html"
DIGESTS = {
    "grid-items/"+_BASE: "b65fd983767150db29b7a5b28d6cb24605e82dacb30f6f93d6af79ae27cc56a2",
    "grid-items/item-with-"+_BASE: "234fb657d0d9d795d43da25441f010cd7448822d994cfce18c1e85874b6c5c05",
}
REF = "../reference/ref-filled-green-100px-square-only.html"


class _Cells(DiagramFixture):
    tags = DiagramFixture.tags | {"table", "tr", "td"}

    def handle_starttag(self, tag, attrs):
        super().handle_starttag(tag, attrs)
        if tag == "table":
            data = dict(attrs)
            if data.get("cellspacing") != "0" or data.get("cellpadding") != "0":
                raise ValueError("expected zero table spacing and padding")
            self.nodes[-1]["attrs"].update(attrs)


def _input(path, grid):
    source = _Cells(path, grid)
    if (source.stack or source.special or source.executable or source.css or source.loose_text
            or any(source.document_attrs.values())):
        raise ValueError("unexpected table document")
    return dict(nodes=source.nodes, css="", selector="*", check_wrapper=True)


def pair(grid, name, ref, browser):
    if ref != REF or sha256((grid/name).read_bytes()).hexdigest() != DIGESTS.get(name):
        raise ValueError("unreviewed table structure")
    test, other = (_input(grid/path, grid) for path in (name, ref))
    a, b = cascade.computed_styles([test, other], browser)
    nodes, match = test["nodes"], other["nodes"]
    if (any(viewport.origin(s, diagram=True) is not False for s in (a, b)) or
            caption(nodes, a) != caption(match, b) or len(match) != 2 or
            [n["tag"] for n in nodes[:2]] != ["p", "div"] or
            [n["tag"] for n in nodes[-4:]] != ["table", "tr", "td", "td"] or
            any(n["text"].strip(reference.SPACE) for n in nodes[1:-2]) or
            [n["text"] for n in nodes[-2:]] != ["\xa0", "\xa0"] or
            a[1].get("display") != "grid" or a[1].get("grid-template-columns") != "max-content"):
        raise ValueError("unexpected two-cell item")
    wrapped = len(nodes) == 7
    if wrapped and (nodes[2]["tag"] != "div" or a[2] != {"selected": True}):
        raise ValueError("expected plain table wrapper")
    table, tr, first, second = a[-4:]
    base = {"display": "table-cell", "selected": True, "vertical-align": "middle"}
    if (table.get("display") != "table" or table.get("box-sizing") != "border-box" or
            table.keys() != {"display", "height", "background-color", "box-sizing", "selected"} or
            tr != base | {"display": "table-row"} or first.get("width") != "100%" or
            first != second | {"width": "100%"} or second.keys() != base.keys() | {"background-color"} or
            not base.items() <= second.items()):
        raise ValueError("unexpected table cell sizing or decoration")
    context = boxes.dimensions(a[1], True)
    diagram.decorate(nodes[1], a[1], context, True)
    items = []
    for node, style in zip((nodes[-4], *nodes[-2:]), (table, first, second), strict=True):
        item = boxes.dimensions(style)
        diagram.put_color(item, "fill", reference.color(style["background-color"]))
        if node["tag"] == "table":
            item["wrapped"] = wrapped
        else:
            item.update(text_char_0=ord(node["text"]), text_em=16)
        items.append(item)
    row = case(nodes[1]["line"], "reftest", boxes.template(a[1]), "item-table",
               context=context, children=items)
    return row | dict(reference=ref, expected_rectangles=reference.rectangles(match[1:], b[1:]))
