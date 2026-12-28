"""Intrinsic sizing matrix: compare each complete Ahem cell with its floated control."""
import re

from .geometry_text import text_fields
from .position_source import declarations
from .position_style import SIDES, px
from .panel_colors import color


def _sheet(doc):
    source, = doc.styles
    clean = re.sub(r"/\*.*?\*/", "", source, flags=re.S).strip()
    prefix = '@import "/fonts/ahem.css";'
    if not clean.startswith(prefix):
        raise ValueError("matrix requires Ahem")
    clean = clean[len(prefix):].strip()
    rules = {}
    while clean:
        rule = re.match(r"([^{}]+)\{([^{}]*)\}\s*", clean)
        if not rule or rule[1].strip() in rules:
            raise ValueError("unrecognized matrix CSS")
        rules[rule[1].strip()] = dict(declarations(rule[2]))
        clean = clean[rule.end():]
    # Hover-only counters never participate in a static reference.
    if rules.pop(".wrap:hover::before") != {"position": "absolute", "font": "initial",
                                          "content": "counter(test, decimal-leading-zero)"}:
        raise ValueError("unexpected counter rule")
    return rules


def _cells(doc, em):
    for wrapper in doc.roots:
        root, = wrapper["children"]
        item, = root["children"]
        kind = root["attrs"]["class"]
        reset = {"class": "wrap", "style": "counter-reset: test; grid-column: 1"}
        if (wrapper["attrs"] not in ({"class": "wrap"}, reset) or root["attrs"] != {"class": kind}
                or item["attrs"].keys() != {"class", "style"} or item["attrs"]["class"] != "item"
                or item.get("text") != {"row": "X X", "col": "X"}[kind] or item["children"]
                or not all(n["tag"] == "div" for n in (wrapper, root, item))):
            raise ValueError("unexpected matrix cell")
        # Ahem zero advance = 1em; convert the units, not the used size.
        css = re.sub(r"(\d+(?:\.\d+)?)(?:em|ch)\b", lambda m: f"{float(m[1])*em:g}px", item["attrs"]["style"])
        yield kind, item["text"], dict(declarations(css)), wrapper["attrs"] == reset


def _properties(test, target):
    a, b = _sheet(test), _sheet(target)
    body = a.pop("body")
    if (body != b.pop("body") or body.get("display") != "grid" or body.keys() != {
            "display", "grid-template-columns", "grid-auto-rows", "font"}):
        raise ValueError("different outer grid")
    font = re.fullmatch(r"(\d+)px/1 Ahem, monospace", body["font"])
    tracks = re.fullmatch(r"repeat\(auto-fill, (\d+px) \1 \1\)", body["grid-template-columns"])
    if not font or not tracks:
        raise ValueError("expected identical fixed-width lanes")
    item = b.pop(".item")
    props, ref = a.pop(".row, .col"), b.pop(".row, .col")
    constraint = a.pop(".wrap > *")
    keyword = constraint["width"]
    if (keyword not in ("min-content", "max-content") or constraint != {
            "width": keyword, "height": keyword, "float": "left"} or
            props != {"display": "flex", "background": ref["background"]} or
            ref.keys() != {"background", "padding", "float"} or ref["float"] != "left" or
            item.keys() != {"padding", "border", "color"} or a.pop(".item") != dict(item, margin=ref["padding"])
            or a.pop(".row") != {"flex-flow": "row"} or a.pop(".col") != {"flex-flow": "column"}
            or b.pop(".wrap") != {"counter-increment": "test"} or
            a.pop(".wrap").keys() != {"width", "height", "counter-increment"} or a or b):
        raise ValueError("unmodeled intrinsic cell appearance")
    width, kind, stroke = item["border"].split()
    if kind != "solid":
        raise ValueError("non-solid cell edge")
    surface = dict(step=px(tracks[1]), row=px(body["grid-auto-rows"]), reset=[],
                   background=color(props["background"]), border=color(stroke), ink=color(item["color"]))
    return int(font[1]), keyword.replace("-", "_"), px(ref["padding"]), px(item["padding"]), px(width), surface


def build(test, target):
    em, keyword, margin, pad, border, surface = _properties(test, target)
    surface.update(em=em, inset=pad + border, stroke=border, words=[])
    expected, boxes = [], []
    for source, control in zip(_cells(test, em), _cells(target, em), strict=True):
        kind, text, props, reset = source
        surface["words"].append(len(control[1].split()))
        if reset:
            surface["reset"].append(len(boxes))
        axis = "width" if kind == "row" else "height"
        if (source[:2] != control[:2] or reset != control[3] or control[2].keys() != {axis}
                or props.keys() - {axis, "flex"}):
            raise ValueError("unexpected matrix order or dimensions")
        style = {"font-family": "Ahem", "font-size": f"{em}px", "line-height": f"{em}px"}
        child = dict(style="flex:" + props["flex"], **text_fields(dict(text=text), style))
        if axis in props:
            child[axis] = px(props[axis])
        for side in SIDES:
            child.update({"padding_" + side: pad, "border_" + side: border, "margin_" + side: margin})
        direction = "row" if kind == "row" else "column"
        box = dict(style="display:flex;flex-flow:" + direction, children=[child])
        box.update({"width_" + keyword: True, "height_" + keyword: True})
        boxes.append(box)
        size = px(control[2][axis])
        w = size if kind == "row" else em
        h = size if kind == "col" else em * (1 if w >= em * len(text) else len(text.split()))
        w, h = w + 2 * (pad + border), h + 2 * (pad + border)
        expected.append([[0, 0, w + 2 * margin, h + 2 * margin], [margin, margin, w, h]])
    return dict(boxes=boxes, expected=expected, comparison="intrinsic-cell-border-boxes", surface=surface)


def compare(case, results):
    mismatches = [i for i, (actual, target) in enumerate(zip(results, case["expected"], strict=True))
                  if actual != target]
    return dict(status="failed" if mismatches or not results else "passed", actual=results,
                mismatched_cells=mismatches)
