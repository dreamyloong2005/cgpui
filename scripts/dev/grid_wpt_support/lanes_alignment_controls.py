"""Compare positioned inline control boxes with identical content and decorations."""
import re

from . import boxes, glyph_paint, lanes_position, reference
from .reftest_header import DiagramFixture, stylesheet

PATH = re.compile(r"grid-lanes/alignment/(?:column-grid-lanes-justify|row-grid-lanes-align)-self-003\.html")
COLOR = {"border-"+d+"-color" for d in reference.SIDES}
PADDING = {"padding-"+d for d in reference.SIDES}
FONT = {"selected", "font-size", "font-family", "line-height"}
PLACE = {"grid-row-start", "grid-row-end", "align-self", "justify-self"}
GRADIENT = "linear-gradient(45deg, rgb(102, 102, 102), rgb(153, 153, 153))"


class Controls(DiagramFixture):
    tags = DiagramFixture.tags | {"input", "button"}

    def handle_starttag(self, tag, attrs):
        data = dict(attrs)
        if tag in ("input", "button"):
            if len(data) != len(attrs) or data.keys()-{"type", "style", "value"}:
                raise ValueError("unexpected control attribute")
            if tag == "input" and (data.get("type") != "text" or data.get("value") not in ("start", "end")):
                raise ValueError("expected a plain text control")
            if tag == "button" and data.keys()-{"style"}:
                raise ValueError("expected a plain button")
        super().handle_starttag(tag, attrs)
        if tag == "input":
            self.nodes[-1]["attrs"].update(data)


def source(path, grid):
    f = Controls(path, grid)
    if (f.executable or f.loose_text or f.stack or f.special or any(f.document_attrs.values()) or
            any(n["tag"] not in ("div", "input", "button") for n in f.nodes)):
        raise ValueError("unexpected control fixture")
    return dict(selector="*", css=stylesheet(f.css), nodes=f.nodes, images={}, check_wrapper=True)


def _control(node, s, axis, stretch):
    if s.get("display") != "inline-block" or stretch != (s.get(axis) == "100%"):
        raise ValueError("unexpected inline-block stretch")
    # This host resolves a stretched button's percentage against the
    # parent's final content size, directly as a *border box*.
    if stretch and node["tag"] == "button":
        n = boxes.dimensions({k: v for k, v in s.items() if k != axis})
        n[axis+"_percent"] = 100
    else:
        n = boxes.dimensions(s)
    if node["tag"] == "div":
        if (node["text"].strip() or s.get("background-image") != GRADIENT or
                s.keys()-FONT-COLOR-{"color", "display", "width", "height", "background-image"}):
            raise ValueError("unexpected alignment gradient")
        return n
    if (s.get("font-family") != "Arial" or "line-height" in s or "background-color" not in s or
            s.keys()-FONT-PADDING-reference.BORDER-{"display", "background-color", "width", "height",
                                                    "box-sizing", "text-align", "overflow-x", "overflow-y"} or
            n.get("padding_top") != n.get("padding_bottom")):
        raise ValueError("unexpected control font or box")
    if node["tag"] == "input":
        if (node["text"] or not n.get("width") or "box-sizing" in s or
                s.get("overflow-x") != "clip" or s.get("overflow-y") != "clip"):
            raise ValueError("unexpected text control sizing")
        text = node["attrs"]["value"]
    else:
        if (s.get("text-align") != "center" or s.get("box-sizing") != "border-box" or
                node["text"] not in ("center", "stretch") or "width" in n or "height" in n):
            raise ValueError("expected an unwrapped control label")
        text = node["text"]
    # The native inline host uses the verified Arial control face.
    return n | glyph_paint.label(text, {"font-size": s["font-size"]})


def _frame(nodes, styles, i, columns, lane):
    frame = dict(styles[i])
    axis, other = ("width", "height") if columns else ("height", "width")
    root = nodes[i]
    if (root["tag"] != "div" or root["parent"] != -1 or root["text"].strip() or
            frame.keys()-FONT-reference.BORDER-{"display", "width", "height", "margin-bottom",
                                                "grid-template-columns", "grid-template-rows", "row-gap", "column-gap"} or
            frame.pop("margin-bottom") != "20px" or frame.get("display") != ("grid-lanes" if lane else "grid")):
        raise ValueError("unexpected control panel")
    row = lanes_position.root_case(root, frame)
    row["context"].update(control_panel=True, native_lane_frame=lane)
    ink = [{k: v for k, v in frame.items() if k != "display"}]
    for j in range(i+1, i+9, 2):
        parent, child = nodes[j:j+2]
        s, leaf = styles[j:j+2]
        if (parent["parent"] != i or parent["tag"] != "div" or parent["text"].strip() or
                child["parent"] != j or (child["tag"] == "div") != (i == 0) or "background-color" not in s or
                s.keys()-PADDING-FONT-COLOR-PLACE-{"color", "background-color", other} or
                s.get("font-family") != ("monospace" if columns else None) or
                any(s.get(key) != frame.get(key) for key in FONT)):
            raise ValueError("unexpected control parent")
        atom = _control(child, leaf, axis, j == i+7)
        box = boxes.dimensions(s)
        box.update(control_line=True, children=[atom], monospace=columns,
                   text_em=boxes.px(s.get("font-size", "16px")))
        if "line-height" in s:
            box["line_height"] = boxes.px(s["line-height"])
        row["children"].append(box)
        ink.append(({k: v for k, v in s.items() if k not in PLACE}, child["tag"], child["text"],
                    child["attrs"], leaf))
    return row, ink


def requests(nodes, styles, ref, css, name, columns, flush):
    if len(nodes) != 18 or len(ref) != 18 or flush is not columns:
        raise ValueError("unexpected control panel count")
    result = []
    for i in (0, 9):
        row, a = _frame(nodes, styles, i, columns, True)
        target, b = _frame(ref, css, i, columns, False)
        if a != b:
            raise ValueError("unmatched child control ink or content")
        result.append(row | dict(reference=name, reference_case=target, panel_index=len(result), nonempty_labels=True))
    return result
