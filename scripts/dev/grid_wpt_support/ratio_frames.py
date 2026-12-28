"""Ordinary Grid ratio sizing: fixed external percentage bases and retained width changes."""
import re

from . import boxes, diagram, reference, reftest_edges, shrinkwrap
from .parsing_cases import case
from .reftest_header import caption, stylesheet

DYNAMIC = "grid-items/aspect-ratio-grid-item-dynamic-container-shrink-001.html"
RATIO = {"grid-definition/grid-auto-repeat-aspect-ratio-001.html",
         "grid-definition/grid-auto-repeat-aspect-ratio-002.html",
         "grid-with-aspect-ratio-uses-content-box-height-for-track-sizing.html"}
_CHANGE = re.compile(r'\s*document\.body\.offsetHeight;\s*document\.getElementById\("grid"\)'
                     r'\.style\.width\s*=\s*"([1-9]\d{0,2}px)";\s*')
_FIELDS = {"selected", "width", "height", "background-color"}


def matches(path):
    return path in RATIO or path == DYNAMIC or shrinkwrap.PATH.fullmatch(path)


def source(path, grid):
    doc = reftest_edges.Document(path, grid)
    css = stylesheet(doc.css)
    if (doc.loose_text or doc.stack or doc.special or doc.scripts_seen != 1 or len(doc.scripts) != 1
            or any(doc.document_attrs.values()) or len(doc.nodes) != 4
            or [i for i, n in enumerate(doc.nodes) if n["attrs"].get("id") == "grid"] != [1]
            or any(n["attrs"].keys() - {"id"} for n in doc.nodes)
            or re.search(r"!\s*important|\[|@|\\|/\*", css, re.I)
            or not (change := _CHANGE.fullmatch(doc.scripts[0]))):
        raise ValueError("expected one literal width assignment after a layout flush")
    return dict(selector="*", nodes=doc.nodes, css=css, images=[], check_wrapper=True,
                shrink_width=boxes.px(change.group(1)))


def _tree(nodes, i, parents):
    if ([n["parent"] for n in nodes[i:]] != parents or
            any(n["tag"] != "div" or n["text"].strip(reference.SPACE) for n in nodes[i:])):
        raise ValueError("unexpected ratio diagram tree")


def _dynamic(nodes, styles, i, ref, css, j, after):
    _tree(nodes, i, [-1, i, i])
    _tree(ref, j, [-1, -1])
    s = styles[i]
    if (s.keys() - {"selected", "width", "grid-template-columns", "display"}
            or s.get("display") != "grid" or "grid-template-columns" not in s
            or "aspect-ratio" not in styles[i+1] or
            any(t.keys() - {"selected", "background-color", "aspect-ratio"} for t in styles[i+1:])):
        raise ValueError("unexpected width mutation host")
    request = diagram.request(nodes, styles, i)
    before = request["context"].pop("width", 0)
    if not 0 < after < before <= 784:
        raise ValueError("expected decreasing definite width")
    request["context"].update(before=before, after=after)
    advance, ink = 0, []
    for t in css[j:]:
        if t.keys() - _FIELDS - {"float"} or t.get("float") != "left":
            raise ValueError("expected two fixed left floats")
        w, h = (reference.length(t.get(k, "")) for k in ("width", "height"))
        if min(w, h) <= 0 or advance + w > 784:
            raise ValueError("empty or wrapping float reference")
        ink.extend(reference.frame(t, advance, 0, w, h, [0]*4))
        advance += w
    if len(ink) != 2:
        raise ValueError("missing float reference paint")
    request.update(property="shrink-width", expected_rectangles=ink)
    return request


def _ratio(nodes, styles, i):
    wrapped = styles[i].get("width") == "min-content"
    if wrapped:
        _tree(nodes, i, [-1, i, i+1])
        outer, inner = styles[i:i+2]
        if (outer.keys() - _FIELDS or inner.keys() - {"selected", "height"}
                or inner.get("height") != "100%" or boxes.px(outer.get("height", "")) <= 0):
            raise ValueError("indefinite or decorated percentage wrapper")
        context = boxes.dimensions(outer, True)
        diagram.decorate(nodes[i], outer, context, True)
        parent = {"height": outer["height"]}
        i += 2
    else:
        _tree(nodes, i, [-1, i] if len(nodes) == i+2 else [-1])
        parent = {}
    s = dict(styles[i])
    ratio = s.pop("aspect-ratio", "")
    if (not ratio or s.get("display") not in ("grid", "inline-grid")
            or s.keys() - {"selected", "display", "background-color", "width", "min-height",
                           "grid-template-columns", "padding-top", "padding-bottom"} - reference.BORDER):
        raise ValueError("unsupported ratio container")
    if wrapped:
        if s.get("display") != "grid" or "width" in s:
            raise ValueError("expected an auto-width block Grid")
        box = boxes.dimensions(boxes.root_limits(s, parent), True)
        diagram.decorate(nodes[i], s, box, True)
        box["declarations"] = "aspect-ratio:" + ratio
        return case(nodes[i]["line"], "reftest", boxes.template(s), "shrink-block",
                    context=context, children=[boxes.dimensions(inner), box])
    if any(t.keys() - {"selected"} for t in styles[i+1:]):
        raise ValueError("unexpected styled row item")
    request = diagram.request(nodes, [*styles[:i], s, *styles[i+1:]], i)
    request["property"] = "shrink-ratio"
    request["context"]["declarations"] = "aspect-ratio:" + ratio
    return request


def pair(nodes, styles, ref, css, path, after):
    header, i = caption(nodes, styles)
    other, j = caption(ref, css)
    if not header or header != other:
        raise ValueError("different shrinkwrap captions")
    if after is not None:
        request = _dynamic(nodes, styles, i, ref, css, j, after)
    elif styles[i].get("float"):
        return shrinkwrap.pair(nodes, styles, i, ref, css, j, path)
    else:
        _tree(ref, j, [-1])
        if css[j].keys() - _FIELDS or not {"width", "height"} <= css[j].keys():
            raise ValueError("expected a fixed reference block")
        request = _ratio(nodes, styles, i)
        request["expected_rectangles"] = reference.rectangles(ref, css)
    request["reference"] = path
    return request
