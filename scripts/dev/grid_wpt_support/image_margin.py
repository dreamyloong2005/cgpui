"""Repeated margin removal on an item with a ratio-only inline SVG."""
import math
import re

from . import boxes, image_changes, protocol, reference
from .parsing_cases import case
from .reftest_header import caption

NAME = "grid-items/replaced-element-015.html"
REF = "reference/replaced-element-015-ref.html"
_SVG = re.compile(r"data:image/svg\+xml,(<svg xmlns='http://www.w3.org/2000/svg' "
                  r"viewBox='0 0 ([1-9]\d{0,2}) ([1-9]\d{0,2})'><rect width='\2' height='\3' fill='green'/></svg>)")
_SCRIPT = re.compile(r"\s*const target = document\.getElementById\('target'\);\s*"
                     r"document\.body\.offsetTop;\s*target\.style\.marginBottom = '';\s*"
                     r"document\.body\.offsetTop;\s*target\.style\.marginBottom = '([1-9]\d{0,2}px)';\s*"
                     r"document\.body\.offsetTop;\s*target\.style\.marginBottom = '';\s*")


class _Document(image_changes.Pending):
    def replaced(self, tag, data, safe):
        if tag != "img" or data.keys() != {"style", "src"} or not (m := _SVG.fullmatch(data["src"])):
            raise ValueError("unsupported inline SVG source")
        return dict(markup=m[1], view_width=int(m[2]), view_height=int(m[3]))


def source(path, grid):
    doc = _Document(path, grid)
    nodes = doc.nodes
    if (doc.special or doc.stack or doc.loose_text or doc.document_attrs or doc.css or
            [(n["tag"], n["parent"]) for n in nodes] != [("p", -1), ("div", -1), ("div", 1), ("img", 2)] or
            [i for i, n in enumerate(nodes) if n["attrs"].get("id") == "target"] != [2] or
            any(n["text"].strip(reference.SPACE) for n in nodes[1:])):
        raise ValueError("unexpected image margin tree")
    dynamic = path.relative_to(grid).as_posix() == NAME
    if dynamic:
        if len(doc.scripts) != 1 or not (m := _SCRIPT.fullmatch(doc.scripts[0])):
            raise ValueError("unsupported repeated item margin program")
        nodes[2]["toggle_margin"] = m[1]
    elif doc.executable:
        raise ValueError("expected a static image margin reference")
    margin = nodes[2].get("toggle_margin")
    if nodes[2]["attrs"].get("style") != ("height: 100%;" + (f" margin-bottom: {margin};" if margin else "")):
        raise ValueError("ambiguous margin removal")
    return dict(selector="*", nodes=nodes, images={}, css="", check_wrapper=True, image_margin=True)


def _request(nodes, styles, dynamic):
    frame, item, image = styles[1:]
    margin = nodes[2].get("toggle_margin")
    if (bool(margin) != dynamic or frame.get("display") != "inline-grid" or
            frame.keys() != {"selected", "display", "width"} or not 0 < reference.length(frame["width"]) <= 784 or
            item != ({"selected": True, "height": "100%"} | ({"margin-bottom": margin} if dynamic else {})) or
            image != {"selected": True, "display": "inline", "height": "100%", "overflow-x": "clip", "overflow-y": "clip"}):
        raise ValueError("unsupported margin or replaced image sizing context")
    child = dict(height_percent=100)
    if margin:
        child["initial_margin"] = reference.length(margin)
    asset = nodes[3]["image"]
    leaf = dict(view_width=asset["view_width"], view_height=asset["view_height"], height_percent=100)
    return case(nodes[1]["line"], "reftest", boxes.template(frame), "image-margin" if dynamic else "image-margin-ref",
                context=boxes.dimensions(frame, root=True), children=[child, leaf], to=asset["markup"])


def pair(nodes, styles, ref, css, name, flush):
    if (name != REF or flush is not False or caption(nodes, styles) != caption(ref, css) or
            nodes[3]["image"] != ref[3]["image"]):
        raise ValueError("different SVGs or document contexts")
    return dict(_request(nodes, styles, True), reference_case=_request(ref, css, False), reference=name)


def _read(value):
    frame, viewport = value.split(" I ")
    size, bounds = list(map(float, frame.split())), list(map(float, viewport.split()))
    if (len(size) != 3 or len(bounds) != 4 or not all(map(math.isfinite, size + bounds))
            or min(size + bounds[2:]) <= 0 or min(bounds[:2]) < 0):
        raise ValueError("invalid image margin frame")
    return dict(frame=size, viewport=bounds)


def compare(row, value, references):
    target = row.get("reference_case")
    if (not target or len(references) != 1 or references[0][0] != "ok" or row["to"] != target["to"] or
            protocol.request(0, row) == protocol.request(0, target)):
        return dict(status="failed", error="missing independent inline SVG reference")
    try:
        actual = _read(value)
        expected = _read(references[0][1])
    except ValueError as error:
        return dict(status="failed", error=str(error))
    return dict(status="passed" if actual == expected else "failed", actual=actual, reference_paint=expected,
                comparison="identical inline SVG viewport, frame and baseline after three margin changes")
