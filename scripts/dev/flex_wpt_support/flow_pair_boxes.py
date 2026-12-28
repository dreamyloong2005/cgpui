"""Translate corresponding source and control documents without sharing geometry."""
from .geometry_boxes import EDGES, FLEX, available, native_box, pixels
from .square_boxes import _paint, color
from .geometry_document import inline_content
from .flow_pair_blocks import prepare


def _item(node, s, parent, root):
    css = dict(s)
    if root:
        css.pop("margin-bottom", None)
    if css.get("display") in FLEX:
        # Multicol does not apply to a flex container. column-gap still does.
        css.pop("column-count", None)
    if css.keys() & {"z-index", "float", "visibility", "order"}:
        raise ValueError("unsupported paired stacking")
    b = native_box(node, css, parent, root)
    if node.get("anonymous_run") or node.get("standalone_label"):
        if not 0 < len(node["text"]) <= 64 or "text_char_0" not in b or "line_height" in b:
            raise ValueError("unsupported anonymous text")
        b["text_anonymous" if node.get("anonymous_run") else "text_label"] = True
    ink = _paint(s, None)
    if node.get("tag") == "canvas":
        ink.update(bitmap=True, source="blank-canvas", resource_rgb=None)
    if s.get("position") == "relative":
        b["relative_container"] = True
    if s.get("overflow-x") in ("auto", "hidden") and s.get("overflow-x") == s.get("overflow-y"):
        ink["clip"] = True
    if text := " ".join(node["text"].split()):
        if node.get("offsets") or s.get("display") in FLEX or "padding-left" in s:
            raise ValueError("mixed paired run")
        ink.update(text=text, font=[s.get(k) for k in ("font-family", "font-size", "line-height", "color")])
        if ink["font"][0] == "Ahem" and " " not in text and text.isalnum():
            ink.update(word=[b["max_content"], b["line_height"]], word_color=color(s.get("color", "rgb(0, 0, 0)")))
    return b, ink


def build(doc, styles):
    doc, styles = prepare(doc, styles)
    first, nodes = doc["start"], doc["nodes"]
    nodes, styles = inline_content(nodes, styles, dict(anonymous_items=True))
    html, body = styles[0].get("wrapper", [{}, {}])
    if html or body.keys() - {"position", "width", "height", *("margin-" + k for k in EDGES)}:
        raise ValueError("unsupported document offsets")
    margins = {k: pixels(body.get("margin-" + k, "8px")) for k in EDGES}
    boxes, layers, local = [], [], {}
    for i in range(first, len(nodes)):
        n, s = nodes[i], styles[i]
        p = n["parent"]
        if p == -1 and s.get("writing-mode") and s.keys() <= {"writing-mode", "selected"}:
            if len(n.get("offsets", [])) != 1 or n["text"].strip() or styles[i+1].get("display") != "flex":
                raise ValueError("unexpected orthogonal wrapper")
            local[i] = None
            continue
        root = p == -1 or local[p] is None
        auto_start = root and s.get("margin-left") == "auto" and s.get("width") == "max-content"
        if auto_start:
            s = {k: v for k, v in s.items() if k != "margin-left"}
        b, ink = _item(n, s, {} if root else styles[p], root)
        if root:
            if s.get("display") not in FLEX or any(k in s for k in ("margin-left", "margin-right", "margin-top")):
                raise ValueError("expected a flex panel")
            if p >= 0 and not {"width", "height"} <= b.keys():
                raise ValueError("indefinite orthogonal wrapper")
            available(b, s, body, margins)
            if b.get("absolute") and "width" not in s and not {"left", "right"} <= s.keys():
                b["shrink_to_fit"] = True
            boxes.append(b)
            layer = dict(ink=[], gap=pixels(s.get("margin-bottom", "0px")))
            if auto_start:
                if "width" in body or "background-color" in s or ink["edges"]:
                    raise ValueError("unexpected auto margin reference")
                layer["align_right"] = 800 - margins["left"] - margins["right"]
            layers.append(layer)
            parent = -1
        else:
            container, parent = local[p]
            container.setdefault("children", []).append(b)
        ink.update(parent=parent)
        local[i] = b, len(layer["ink"])
        layer["ink"].append(ink)
    if not boxes:
        raise ValueError("no native flex panel")
    return boxes, layers
