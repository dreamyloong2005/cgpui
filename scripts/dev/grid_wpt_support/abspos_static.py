"""Compare a static item anchor with an independently positioned two-float reference."""
import re

from . import boxes, diagram, protocol, reference
from .parsing_cases import case
from .reftest_header import DiagramFixture, stylesheet

PATH = re.compile(r"abspos/descendant-static-position-00[1-4](?:-ref)?\.html")
BASE = {"selected", "direction", "background-color"}
EDGES = {"padding-left", "border-left-width", "border-left-style", "border-left-color"}
FLOAT = {"float", "width", "height"}
GRID = {"display", "position", "width", "grid-template-rows", "grid-template-columns", "justify-content",
        "margin-left", "selected", "direction"} | reference.BORDER | {"padding-"+d for d in reference.SIDES}


class _Fixture(DiagramFixture):
    heading = False

    def handle_data(self, data):
        if not self.stack and not self.special and data.strip(reference.SPACE):
            if self.heading or self.nodes or data.strip(reference.SPACE) != "There should be no red:":
                raise ValueError("unexpected static positioning caption")
            self.heading = True
        else:
            super().handle_data(data)


def source(path, grid):
    f = _Fixture(path, grid)
    if (not f.heading or f.executable or f.special or f.stack or f.loose_text
            or any(f.document_attrs.values())):
        raise ValueError("unverified static positioning shell")
    return dict(selector="*", nodes=f.nodes, css=stylesheet(f.css), check_wrapper=True, images={})


def _pair(n, style, floats, rtl):
    if (style.keys()-BASE-EDGES-{"position", "grid-column-start", "grid-column-end", "margin-top", "margin-left"}
            or style.get("position") != "absolute"
            or not {"grid-column-start", "grid-column-end"} <= style.keys()):
        raise ValueError("unsupported absolute float owner")
    box = boxes.dimensions(style)
    diagram.decorate(n, style, box, False)
    for label, child in zip(("first", "second"), floats, strict=True):
        if (child.keys()-BASE-FLOAT or not FLOAT <= child.keys()
                or child.get("float") != ("right" if rtl else "left")
                or any(child[key] != floats[0][key] for key in FLOAT)):
            raise ValueError("expected equal-sized directional floats")
        ink = reference.color(child.get("background-color", "transparent"))
        if not ink:
            raise ValueError("expected two painted floats")
        diagram.put_color(box, label, ink)
    w, h = (reference.length(floats[0][k]) for k in ("width", "height"))
    if min(w, h) <= 0:
        raise ValueError("empty position floats")
    return box | dict(float_pair=True, float_width=w, float_height=h, float_right=rtl)


def _grid(nodes, styles, index, host):
    stride = 5 if host else 4
    k = stride*index
    group, css = nodes[k:k+stride], styles[k:k+stride]
    root = dict(css[0])
    rtl = root.get("direction") == "rtl"
    if ([n["parent"] for n in group] != ([-1, k, k+1, k+2, k+2] if host else [-1, k, k+1, k+1])
            or any(n["tag"] != "div" or "image" in n or n["text"].strip(reference.SPACE) for n in group)
            or any(s.get("direction") != root.get("direction") for s in css)
            or root.keys()-GRID or root.get("display") != "grid" or root.get("position") != "relative"
            or root.get("direction") not in (None, "rtl") or "width" not in root):
        raise ValueError("unexpected static positioning grid")
    dx = reference.length(root.pop("margin-left", "0px"))
    context = boxes.root_box(root, {}) | dict(shift_x=dx)
    diagram.decorate(group[0], root, context, True)
    box = _pair(group[-3], css[-3], css[-2:], rtl)
    if host:
        style = dict(css[1])
        if style.pop("background-clip", None) != "content-box" or style.keys()-BASE-EDGES:
            raise ValueError("unexpected static anchor edges")
        ink = reference.color(style.pop("background-color", "transparent"))
        if not ink:
            raise ValueError("missing static background")
        anchor = boxes.dimensions(style)
        diagram.decorate(group[1], style, anchor, False)
        diagram.put_color(anchor, "content_fill", ink)
        box = anchor | dict(block_anchor=True, float_anchor=True, anchor_right=rtl, children=[box])
    if not all(reference.length(root.get("border-"+d+"-width", "0px")) > 0 for d in reference.SIDES):
        raise ValueError("missing static panel frame edges")
    return case(group[0]["line"], "reftest", boxes.template(root),
                context=context, children=[box])


def panels(nodes, styles, ref, css, name, path):
    count = 6 if path.endswith(("002.html", "004.html")) else 5
    if len(nodes) != count*5 or len(ref) != count*4 or not PATH.fullmatch(name) or "-ref" not in name:
        raise ValueError("incomplete static positioning panels")
    rows = []
    for k in range(count):
        row, other = _grid(nodes, styles, k, True), _grid(ref, css, k, False)
        if protocol.request(0, row) == protocol.request(0, other):
            raise ValueError("identical static positioning requests")
        rows.append(row | dict(reference_case=other, reference=name, panel_index=k, held_tile=k))
    return rows
