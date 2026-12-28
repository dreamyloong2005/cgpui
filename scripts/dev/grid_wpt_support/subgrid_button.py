"""HTML button sharing Grid or lane tracks vs an independently cascaded div."""
import re

from . import boxes, cascade, diagram, layout_grid_model, reference, viewport
from .reftest_header import stylesheet


def _source(grid, path):
    doc = layout_grid_model.ButtonDocument(grid / path, grid)
    if doc.executable or doc.stack or doc.loose_text or doc.special or any(doc.document_attrs.values()):
        raise ValueError("unexpected button document")
    return dict(nodes=doc.nodes, css=stylesheet(doc.css), selector="*", check_wrapper=True)


def _panel(doc, css, button, lanes=False):
    nodes = doc["nodes"]
    columns = css[1].get("grid-template-columns") == "subgrid" if len(css) > 1 else False
    if (len(nodes) < 3 or [n["parent"] for n in nodes] != [-1, 0]+[1]*(len(nodes)-2) or
            [n["tag"] for n in nodes] != ["div", "button" if button else "div"]+["span"]*(len(nodes)-2) or
            any(n["text"].strip(reference.SPACE) for n in nodes[:2]) or
            viewport.origin(css, diagram=True) is not False or
            css[0].get("display") != ("grid-lanes" if lanes else "grid") or css[1].get("display") != "grid" or
            not columns and (not lanes or css[1].get("grid-template-rows") != "subgrid") or
            css[1].get("box-sizing") != ("border-box" if button else None) or
            any(css[1].get("border-"+d+"-style") != "solid" for d in reference.SIDES)):
        raise ValueError("unexpected button subgrid tree")
    for node, s in zip(nodes[2:], css[2:], strict=True):
        if (not re.fullmatch(r"[a-z]+|,", node["text"]) or s.keys()-{"selected", "text-align"} or
                s.get("text-align", "start") not in ("start", "right")):
            raise ValueError("expected a single unbreakable button word")
    root = css[0] | {"display": "grid"}
    row = diagram.request(nodes, [root, css[1], *({"selected": True} for _ in nodes[2:])], 0)
    if lanes:
        row["declarations"] = boxes.template(css[0])
        row["context"].update(grid_profile=1, lane_tree=True)
    for leaf, s in zip(row["children"][0]["children"], css[2:], strict=True):
        if s.get("text-align") == "right":
            leaf["rtl_word"] = True
    if button:
        row["context"].update(button_host=True, button_columns=columns)
    return row | dict(property="grid-panel", label_panel=True)


def pair(grid, name, ref, browser, lanes=False):
    test, control = (_source(grid, p) | dict(lanes=lanes) for p in (name, ref))
    styles, other = cascade.computed_styles([test, control], browser)
    if styles is None or other is None:
        raise ValueError("browser lacks lane cascade support")
    row, target = _panel(test, styles, True, lanes), _panel(control, other, False, lanes)
    return row | dict(reference=ref, reference_case=target)
