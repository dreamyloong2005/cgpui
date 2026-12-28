"""Grid display with a red HTML-table underlay and table-only control."""
from hashlib import sha256

from . import boxes, cascade, diagram, glyph_paint, reference, viewport
from .fixtures import Fixture
from .parsing_cases import case
from .reftest_header import caption, stylesheet

BLOCK = "grid-model/display-grid.html"
INLINE = "grid-model/display-inline-grid.html"
FRACTIONS = ("grid-definition/fr-unit.html", "grid-definition/fr-unit-with-percentage.html")
NAMES = (BLOCK, INLINE)
# Restrict the HTML table model to the reviewed collapsed-border rules,
# unspanned cells and the exact whitespace around the inline sibling.
_DIGEST = {
    FRACTIONS[0]: "5002f2cacc37bf549fd55df44e82a8da28606e601f51575a2d06dd41e35c5390",
    FRACTIONS[1]: "e34173f5a1722e20fbf7c14daae140ffb5651222aa85288588bbdece51853cfa",
    "reference/fr-unit-ref.html": "76482a60a52896cf5115684675d106557c014b4db7ad4a13c8f670553e4b8745",
    "reference/fr-unit-with-percentage-ref.html": "76482a60a52896cf5115684675d106557c014b4db7ad4a13c8f670553e4b8745",
    BLOCK: "247145ef03ee44ed5efc5018a3bc272757569978c0f92d3e0ff449b717b32ce2",
    INLINE: "1b4b4a4dbe20384985c0cb52c2c65fe0ef28c5603bda548a04405479dea2fc0a",
    "reference/display-grid-ref.html": "cd8c006dbf9725d37f819bd905135832d447a8fcf867714d5da13d5745646813",
    "reference/display-inline-grid-ref.html": "de84d5797ac08bef3385d44ce09b13e630ec935d4dff108360c9f075a5c2f6c8",
}


class _Display(Fixture):
    tags = {"table", "tbody", "tr", "td", "div", "p", "span"}


def _source(grid, name):
    path = grid / name
    if sha256(path.read_bytes()).hexdigest() != _DIGEST.get(name):
        raise ValueError("unreviewed display table")
    doc = _Display(path, grid)
    if doc.executable or doc.special or doc.loose_text or doc.stack or "border-collapse:collapse" not in doc.css[0]:
        raise ValueError("unsupported display table")
    return dict(selector="*", css=stylesheet(doc.css), nodes=doc.nodes, check_wrapper=True)


def _label(node, style):
    run = (dict(text_em=16, text_char_0=160) if node["text"] == "\xa0"
           else glyph_paint.label(node["text"], style))
    b = boxes.dimensions(style) | run
    diagram.put_color(b, "fill", reference.color(style.get("background-color", "transparent")))
    return b


def _table(nodes, styles, start, inline_wrapper):
    box, table = styles[start:start+2]
    if inline_wrapper:
        if box != {"display": "inline-block", "clear": "right"}:
            raise ValueError("expected inline-block table control")
    elif (box.get("position") != "absolute" or box.get("z-index") != "-1" or
          box.get("top") != "0px" or box.get("left") != "0px"):
        raise ValueError("missing negative table layer")
    if (table.get("display") != "table" or table.get("box-sizing") != "border-box" or
            set(table) != {"display", "box-sizing", "width", "height"} or
            not inline_wrapper and any(table[k] != "100%" for k in ("height", "width"))):
        raise ValueError("unexpected table dimensions")
    result = [boxes.dimensions(box), boxes.dimensions(table)]
    first_row_fixed = "height" in styles[start+4]
    for i, offset in enumerate((4, 5, 7, 8)):
        node, s = nodes[start+offset], styles[start+offset]
        if (node["tag"] != "td" or s.get("display") != "table-cell" or s.get("vertical-align") != "top" or
                ("width" in s) != (i % 2 == 0) or ("height" in s) != ((i < 2) == first_row_fixed) or
                s.keys() - {"display", "vertical-align", "width", "height", "background-color"}):
            raise ValueError("unexpected display table cell")
        result.append(_label(node, s))
    return result


def _tree(nodes, css, inline, test):
    if css[0].get("wrapper") != [{}, {}] or viewport.origin(css, diagram=True) is not False:
        raise ValueError("unexpected table viewport")
    title, start = caption(nodes, css)
    styles = [{k: v for k, v in s.items() if k != "selected"} for s in css]
    parent = styles[1]
    if start != 1 or parent.get("position") != "relative" or inline != (set(parent) == {"position"}):
        raise ValueError("unexpected relative display wrapper")
    ctx = boxes.dimensions(parent, True) | dict(inline_host=inline, available_width=784)
    index = 2 + (5+int(inline) if test else 0)
    children = _table(nodes, styles, index, inline and not test)
    track = ""
    if test:
        root = styles[2]
        if root.get("display") != ("inline-grid" if inline else "grid"):
            raise ValueError("missing display test Grid")
        track = boxes.template(root)
        children.append(boxes.dimensions(root))
        for i in range(3, 7):
            children.append(_label(nodes[i], styles[i]))
    if inline:
        sibling = 7 if test else len(nodes)-1
        if styles[sibling] != {"display": "inline", "vertical-align": "top"}:
            raise ValueError("expected top-aligned inline sibling")
        children.append(glyph_paint.label(nodes[sibling]["text"], styles[sibling]))
    return title, case(nodes[2]["line"], "reftest", track, "model-display", context=ctx, children=children)


def pair(grid, name, ref, browser):
    if ref != "reference/" + name.split("/")[-1].replace(".html", "-ref.html"):
        raise ValueError("unexpected display table reference")
    a, b = _source(grid, name), _source(grid, ref)
    css, control = cascade.computed_styles([a, b], browser)
    title, test = _tree(a["nodes"], css, name == INLINE, True)
    other, target = _tree(b["nodes"], control, name == INLINE, False)
    if title != other:
        raise ValueError("different display captions")
    return test | dict(reference=ref, reference_case=target)
