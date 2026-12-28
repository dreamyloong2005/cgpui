"""Nested definite sizes and clamped single lines vs solid block diagrams."""
import re

from . import flows_rgb
from .flows_source import Panel, cascade
from .position_style import px
from .reference_source import local_pair

TARGET = re.compile(r"flexbox-(?:single-line-clamp-[123]|definite-sizes-00[1-4])\.html")


def _read(path, url):
    doc = Panel(path, url)
    if doc.scripts or doc.headings or doc.ahem:
        raise ValueError("unexpected non-static nested test")
    # The only body rule clips scrollbars from the transparent 9999px-tall
    # grandchild. Never truncate painted overflow to the expected square.
    doc.no_scrollbars = False
    for i, css in enumerate(doc.styles):
        sheet, hits = re.subn(r"body\s*\{\s*overflow\s*:\s*hidden\s*;?\s*\}", "", css)
        if hits:
            if hits != 1 or doc.no_scrollbars or not path.name.startswith("flexbox-definite-sizes-"):
                raise ValueError("unexpected viewport hint")
            doc.styles[i] = sheet
            doc.no_scrollbars = True
    cascade(doc, 16)
    return doc


def _blocks(node, x, y, available):
    """Only ordinary zero-margin blocks; determine auto height from child flow."""
    s = node["style"]
    if (s.keys() - {"display", "border", "box-sizing", "background", "width", "height", "max-height"}
            or s.get("display", "block") != "block" or s.get("box-sizing", "border-box") != "border-box"
            or node["tag"] != "div" or node.get("text")):
        raise ValueError("unexpected control block")
    edge, color = flows_rgb.border(s)
    extra = 0 if "box-sizing" in s else 2 * edge
    width = px(s["width"]) + extra if "width" in s else available
    descendants, advance = [], 0
    for child in node["children"]:
        child_ink, h = _blocks(child, x + edge, y + edge + advance, width - 2 * edge)
        descendants.extend(child_ink)
        advance += h
    height = px(s["height"]) + extra if "height" in s else advance + 2 * edge
    if "max-height" in s:
        height = min(height, px(s["max-height"]) + extra)
    if min(width, height) < 2 * edge or width > available:
        raise ValueError("unsupported reference overflow")
    frame = [x, y, width, height]
    ink = [[*frame, flows_rgb.fill(s)]] if "background" in s else []
    ink.extend(flows_rgb.outline(frame, edge, color))
    return ink + descendants, height


def collect(path, row, ref):
    try:
        test, control = local_pair(path, row, ref, _read)
        if test.caption != control.caption or control.no_scrollbars:
            return []
        host, = control.roots
        expected, _ = _blocks(host, 0, 0, control.available)
        if not expected:
            return []
        data = flows_rgb.build(test)
        data.update(comparison="nested-solid-rgb", expected=expected, body_overflow_hidden=test.no_scrollbars)
        return [dict(kind="reftest", name=path.name, reference=ref, **data)]
    except (ValueError, KeyError, TypeError):
        return []
