"""Replay body overflow propagation without materializing a browser layout."""
from hashlib import sha256

from . import cascade, diagram, glyph_paint, reference
from .parsing_cases import case
from .reftest_header import DiagramFixture, stylesheet
from .scroll_paint import DX

NAME = "alignment/grid-container-auto-margins-scrollbars-001.html"
REF = "reference/grid-container-auto-margins-scrollbars-001-ref.html"
HASH = "dbef8abf00a031cfc123054efb16825375bde784b39c8eb2b13724c9792e6717"
MARGIN = {"margin-left": "auto", "margin-right": "auto", "selected": True}


def _source(grid, name):
    path = grid / name
    if name == NAME and sha256(path.read_bytes()).hexdigest() != HASH:
        raise ValueError("unreviewed body overflow script")
    f = DiagramFixture(path, grid)
    if (len(f.nodes) != 2 or f.stack or f.special or f.loose_text or any(f.document_attrs.values())
            or (name == REF and f.executable) or len(f.scripts) != int(name == NAME)
            or any(n["tag"] != "div" or n["parent"] != -1 or "image" in n for n in f.nodes)):
        raise ValueError("unexpected full-height body diagram")
    return dict(selector="*", nodes=f.nodes, css=stylesheet(f.css), check_wrapper=True, images={})


def _request(fixture, styles, native):
    nodes = fixture["nodes"]
    top, bottom = styles
    document, body = top.pop("wrapper")
    frame = {"height": "600px"}
    if native:
        frame.update({"display": "grid", "grid-template-columns": "auto", "grid-template-rows": "1fr auto"})
    else:
        frame.update(position="relative")
    if (document or body != frame or top != (MARGIN if native else MARGIN | {"width": "fit-content"})
            or "height" not in bottom or not reference.color(bottom.get("background-color", "transparent"))):
        raise ValueError("unknown document box or label style")
    strip = {"height": bottom["height"], "background-color": bottom["background-color"], "selected": True}
    if bottom != (strip if native else strip | {"position": "absolute", "bottom": "0px", "width": "100%"}):
        raise ValueError("invalid body footer")
    settings = dict(document_width=800, document_height=600, body_margin=8, bar_width=DX)
    if native:
        tree = [dict(tag="body", text="", attrs={}, parent=-1, line=1), *[dict(n, parent=0) for n in nodes]]
        row = diagram.request(tree, [body, top, bottom], 0)
        row["context"].pop("width")
        row["context"].update(settings)
        row.update(property="grid-scroll-document")
        return row
    children = []
    for n, style in zip(nodes, styles, strict=True):
        item = glyph_paint.label(n["text"], style)
        diagram.decorate(n, style, item, False)
        children.append(item)
    children[1].update(height=reference.length(bottom["height"]))
    return case(1, "reftest", property="grid-scroll-document-block",
                context=settings | dict(height=reference.length(body["height"])), children=children)


def pair(grid, name, ref, browser):
    if (name, ref) != (NAME, REF):
        raise ValueError("unexpected body overflow reference")
    inputs = [_source(grid, p) for p in (name, ref)]
    sheets = cascade.computed_styles(inputs, browser)
    row, block = [_request(f, s, i == 0) for i, (f, s) in enumerate(zip(inputs, sheets, strict=True))]
    return row | dict(reference=ref, reference_case=block)
