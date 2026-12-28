"""Ordinary non-Grid hosts around Grid and its formatting-context boundaries."""
import re

from . import boxes, cascade, diagram, glyph_paint, reference, viewport
from .parsing_cases import case
from .reftest_sources import fixture_input

PADDING = "grid-model/grid-container-percentage-padding-orthogonal-parent-001.html"
MARGINS = "grid-model/grid-margins-no-collapse-002.html"
FLOATS = "grid-model/grid-floats-no-intrude-002.html"
NAMES = {PADDING, MARGINS, FLOATS}


def authored_margin(fixture, styles):
    """Keep a simple calc() intact until CGPUI resolves its percentage basis."""
    # The CSSOM computed value drops the zero-pixel term. Verify both the
    # sole author declaration and its target before restoring that input.
    css = fixture["css"]
    match = re.search(r"#([\w-]+)\s*\{[^{}]*margin-top\s*:\s*(calc\((\d+%) - 0px\))\s*;[^{}]*\}", css)
    if not match or css.count("margin") != 1 or len(styles) != len(fixture["nodes"]):
        raise ValueError("ambiguous authored margin")
    target, = [s for n, s in zip(fixture["nodes"], styles, strict=True)
               if n["attrs"].get("id") == match[1] and "style" not in n["attrs"]]
    if target.get("margin-top") != match[3]:
        raise ValueError("computed margin does not match calc")
    target["margin-top"] = match[2]


def _padding(nodes, styles, test):
    parent, root, leaf = styles[1:]
    padding = {"padding-" + side for side in reference.SIDES}
    if ([n["parent"] for n in nodes] != [-1, -1, 1, 2] or any(n["text"].strip() for n in nodes[1:]) or
            set(parent) != {"width", "height", "writing-mode"} or parent["writing-mode"] != "vertical-rl" or
            set(root) != {"display", "grid-template-columns"} | padding or root["display"] != "grid" or
            any(not root[key].endswith("%" if test else "px") for key in padding) or
            set(leaf) != {"width", "height", "background-color"}):
        raise ValueError("unexpected orthogonal Grid block")
    # Preserve even fixed lengths on the control side as CSS, independently
    # parsed by the native Grid placement parser.
    host = boxes.dimensions(parent, True)
    host.update(declarations=boxes.declarations(root, padding))
    item = boxes.dimensions(leaf)
    diagram.decorate(nodes[-1], leaf, item, False)
    return case(nodes[2]["line"], "reftest", boxes.template(root), "model-padding",
                context=host, children=[item], underlying=parent["writing-mode"])


def _margins(nodes, styles, test):
    if ([n["tag"] for n in nodes] != ["div", "div", "div", "p", "div", "div", "p"] or
            [n["parent"] for n in nodes] != [-1, -1, 1, 2, 1, 1, 5] or
            styles[1] != ({"display": "grid"} if test else {"float": "left"}) or
            any(nodes[i]["text"].strip() or styles[i] for i in (2, 5)) or nodes[1]["text"].strip()):
        raise ValueError("unexpected non-collapsing margin tree")
    children = []
    for i in (3, 4, 6):
        s = styles[i].copy()
        if not test and i != 3:
            if s.pop("float", None) != "left" or i == 6 and s.pop("clear", None) != "both":
                raise ValueError("expected margin control with clearing float")
        if set(s) != {"margin-top", "margin-bottom"} or not nodes[i]["text"].isalpha():
            raise ValueError("unexpected paragraph margins")
        children.append(boxes.dimensions(s) | glyph_paint.label(nodes[i]["text"], s))
    return case(nodes[1]["line"], "reftest", boxes.template(styles[1]), "model-margins",
                context=dict(available_width=784), children=children)


def _float_label(node, style, test):
    if test:
        if style != {"float": "left", "clear": "both"}:
            raise ValueError("expected a cleared float")
    elif style and (set(style) != {"color"} | {"border-"+s+"-color" for s in reference.SIDES}):
        raise ValueError("unsupported float control label")
    if not node["text"].isalpha():
        raise ValueError("unexpected float text")
    b = glyph_paint.label(node["text"], style)
    if "color" in style:
        diagram.put_color(b, "ink", reference.color(style["color"]))
    return b


def _floats(nodes, styles, test):
    root = styles[1]
    if (any(n["tag"] != "div" for n in nodes) or nodes[1]["text"].strip() or
            test and (set(root) != {"display", "width", "grid-auto-columns", "grid-auto-rows", "background-color"}
                          or root["display"] != "grid" or root["width"] != "fit-content") or not test and root):
        raise ValueError("unexpected float diagram root")
    ctx = dict(available_width=784)
    if test:
        diagram.decorate(nodes[1], root, ctx, True)
    children = []
    i = 2
    for index, count in enumerate((4, 0 if test else 4, 0, 0)):
        if i >= len(nodes) or nodes[i]["parent"] != 1 or nodes[i]["text"].strip():
            raise ValueError("missing float diagram cell")
        s = styles[i].copy()
        if not test:
            if (s.pop("float", None) != "left" or s.pop("clear", None) != ("left" if index == 2 else None) or
                    s.pop("position", None) != ("relative" if index == 0 else None)):
                raise ValueError("unexpected reference float position")
        if set(s) != {"background-color", "grid-column-start", "grid-row-start"} | (
                set() if test else {"min-height", "width"}):
            raise ValueError("unsupported cell style")
        child = boxes.dimensions(s)
        diagram.put_color(child, "fill", reference.color(s["background-color"]))
        children.append(dict(child, lines=count))
        for j in range(i+1, i+1+count):
            if j >= len(nodes) or nodes[j]["parent"] != i:
                raise ValueError("expected a column of cleared floats")
            children.append(_float_label(nodes[j], styles[j], test))
        i += count+1
    if i != len(nodes):
        raise ValueError("extra float cells")
    return case(nodes[1]["line"], "reftest", boxes.template(root), "model-floats", context=ctx, children=children)


def pair(grid, name, ref, browser):
    docs = [fixture_input(n, grid, False) for n in (name, ref)]
    result = []
    build = {FLOATS: _floats, MARGINS: _margins, PADDING: _padding}[name]
    for doc, css in zip(docs, cascade.computed_styles(docs, browser), strict=True):
        if (doc["images"] or not css or css[0].get("wrapper") != [{}, {}] or
                viewport.origin(css, diagram=True) is not False):
            raise ValueError("unexpected Grid block context")
        nodes = doc["nodes"]
        styles = [{k: v for k, v in s.items() if k != "selected"} for s in css]
        if (len(nodes) < 2 or nodes[0]["parent"] != -1 or nodes[1]["parent"] != -1 or
                nodes[0]["text"] != docs[0]["nodes"][0]["text"] or any("has_comment" in n for n in nodes) or
                nodes[0]["tag"] != ("p" if name == PADDING else "div") or
                name == PADDING and any(n["tag"] != "div" for n in nodes[1:]) or
                styles[0] != ({"margin-top": "16px", "margin-bottom": "16px"} if name == PADDING else {})):
            raise ValueError("different block captions")
        result.append(build(nodes, styles, not result))
    return result[0] | dict(reference=ref, reference_case=result[1])
