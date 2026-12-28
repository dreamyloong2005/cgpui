"""Fixed-height row lanes followed by one bottom-of-document scroll."""
import re

from . import glyph_paint, lanes_diagram, reference
from .lanes_repeat import BASE
from .reftest_edges import Document
from .reftest_header import stylesheet

PATH = re.compile(BASE + r"intrinsic-auto-repeat/row-auto-repeat-auto-\d+(?:-ref)?\.html")
PROGRAM = re.compile(r"\s*window\.scrollTo\(0, document\.body\.scrollHeight\);\s*")


def source(path, grid):
    doc = Document(path, grid)
    if (doc.stack or doc.special or doc.loose_text or any(doc.document_attrs.values()) or
            doc.scripts_seen != 1 or len(doc.scripts) != 1 or not PROGRAM.fullmatch(doc.scripts[0]) or
            not path.read_text(encoding="utf-8-sig").lower().startswith("<!doctype html>")):
        raise ValueError("expected one standards-mode bottom scroll")
    return dict(selector="*", nodes=doc.nodes, css=stylesheet(doc.css), images={}, check_wrapper=True,
                repeat_scroll=True)


def _request(nodes, styles):
    root = styles[0]
    if (root.keys() - {"selected", "display", "grid-template-rows", "width", "height",
                        "fit-tolerance", "background-color"} or root.get("display") != "grid-lanes" or
            root.get("grid-template-rows", "").startswith("subgrid") or
            not 600 < reference.length(root.get("height", "")) < 4096 or
            not 0 < reference.length(root.get("width", "")) <= 750 or
            not 1 < len(nodes) <= 32 or "background-color" not in root):
        raise ValueError("unexpected scrolling row container")
    for i, (node, style) in enumerate(zip(nodes, styles, strict=True)):
        if (node["tag"] != "div" or "image" in node or node["parent"] != (0 if i else -1) or
                i and (not node["text"].strip() or "background-color" not in style or
                       style.keys() - {"selected", "width", "height", "grid-row-start", "background-color"} or
                       min(reference.length(style.get(k, "")) for k in ("width", "height")) <= 0)):
            raise ValueError("expected a single fixed lane tree")
    query = lanes_diagram.request(nodes, styles, 0, False)
    if not query["context"].get("lane_rows") or not glyph_paint.has_labels(query):
        raise ValueError("missing Grid Lanes text or rows")
    query["context"].update(viewport_width=800, viewport_height=600, body_margin=8)
    return query | dict(property="lane-page-scroll")


def pair(nodes, styles, ref, ref_styles, name):
    return _request(nodes, styles) | dict(reference=name, reference_case=_request(ref, ref_styles))


def _scroll(query, value):
    ctx = query["context"]
    offset, data = value.split(" | ")
    offset = int(offset)
    if not 0 < offset < 65536:
        raise ValueError("invalid document scroll position")
    margin = ctx["body_margin"]
    if list(map(float, data.split()[:7])) != [margin, margin-offset, ctx["width"], ctx["height"],
                                                *(ctx["fill_"+c] for c in "rgb")]:
        raise ValueError("missing scrolled background")
    return offset, data


def compare(query, value, references):
    target = query.get("reference_case")
    if len(references) != 1 or references[0][0] != "ok" or not target:
        return dict(status="failed", error="missing independent scroll reference")
    try:
        x, a = _scroll(query, value)
        y, b = _scroll(target, references[0][1])
    except ValueError as error:
        return dict(status="failed", error=str(error))
    if x != y:
        return dict(status="failed", error="different native document scroll positions")
    return glyph_paint.compare(query, a, [("ok", b)]) | dict(scroll_y=x)
