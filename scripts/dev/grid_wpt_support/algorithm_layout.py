"""Dispatch sizing-only formatting contexts by their authored CSS and structure."""
import re

from . import algorithm_diagrams, algorithm_prose, algorithm_sources, cascade, reference, viewport
from .reftest_header import caption

PROSE = re.compile(r"<p>[^<\n]+<p>|<h1>|display\s*:\s*flex[^{}]*>[\s\n]*<div[^>]*align-items\s*:\s*baseline")
DIAGRAM = re.compile(r"background\s*:\s*linear-gradient|\bappendChild\b|\.style\.height\s*="
                     r"|rgba\([^)]*,\s*0\)|display\s*:\s*inline-block")


def document(grid, name, ref, browser):
    source = (grid/name).read_text(encoding="utf-8")
    prose = PROSE.search(source)
    margins = "directionRTL" in source and "margin-bottom" in source
    if not (prose or margins or DIAGRAM.search(source)):
        return None
    doc = algorithm_sources.source(grid/name, grid, dynamic="<script" in source)
    match = algorithm_sources.source(grid/ref, grid)
    styles, css = cascade.computed_styles([doc, match], browser)
    if not styles or not css or styles[0].get("wrapper") != css[0].get("wrapper") or any(
            viewport.origin(s, diagram=True) is not False for s in (styles, css)):
        raise ValueError("unexpected sizing viewport")
    nodes, other = doc["nodes"], match["nodes"]
    if prose:
        return algorithm_prose.requests(nodes, styles, other, css, ref)
    if margins:
        return algorithm_diagrams.margins(nodes, styles, other, css, ref)
    heading, start = caption(nodes, styles)
    expected, _ = caption(other, css)
    if heading != expected:
        raise ValueError("different sizing captions")
    row = algorithm_diagrams.single(doc, styles, start)
    return [row | dict(reference=ref, expected_rectangles=reference.rectangles(other, css))]
