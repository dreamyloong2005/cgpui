"""Grid baseline alignment vs authored self-alignment, padding or inline-block references."""
import re

from . import boxes, diagram, protocol, reference
from .parsing_cases import case

PATH = re.compile(r"alignment/grid-item-(?:(?:content|mixed)-baseline-00[1-4]|self-baseline-001)\.html")
FONT = {"font-family", "font-size", "line-height", "selected", "writing-mode", "text-orientation", "direction"}
MARGIN = {"margin-" + d for d in reference.SIDES}
BASE = FONT | MARGIN | reference.BORDER | {"padding-" + d for d in reference.SIDES}
LEAF = BASE | {"display", "align-content", "align-self", "justify-self", "order", "background-color",
               "background-clip", "box-sizing", "height", "width", "visibility"}
_LAST = re.compile(r"\.lb\s*\{\s*align-content:\s*last baseline\s*;\s*(?:place-self:\s*self-end|"
                   r"align-self:\s*self-end;\s*justify-self:\s*self-end)\s*;?\s*\}")


def _styles(source, styles):
    # Some inert CSSOM hosts omit unsupported 'last baseline' on block
    # content. Preserve the authored declaration from a single verified
    # class rule. Do not convert it into a baseline *self* alignment.
    css = source["css"]
    if not _LAST.search(css):
        if re.search(r"\balign-content\s*:\s*last\b", css):
            raise ValueError("unrecognized last-baseline rule")
        return styles
    if len(_LAST.findall(css)) != 1 or len(re.findall(r"\.lb\b", css)) != 1:
        raise ValueError("ambiguous last-baseline cascade")
    result = []
    for node, s in zip(source["nodes"], styles, strict=True):
        if "lb" in node["attrs"].get("class", "").split():
            if (node["tag"] != "span" or "style" in node["attrs"] or s.get("align-content") not in
                    (None, "last baseline") or s.get("align-self") != "self-end"
                    or s.get("justify-self") != "self-end"):
                raise ValueError("unsupported last-baseline override")
            s = s | {"align-content": "last baseline"}
        result.append(s)
    return result


def _span(node, style, frame, inline, columns):
    text = node["text"]
    if (style.keys() - LEAF or style.get("display", "block") != ("inline-block" if inline else "block")
            or "visibility" in style and (not columns or style["visibility"] != "hidden")
            or not re.fullmatch("[A-Z](?:\0[A-Z])?", text)
            or style.get("align-content") not in (None, "baseline", "last baseline")):
        raise ValueError("unsupported baseline span")
    box = boxes.dimensions(style)
    for key, initial in (("writing-mode", "horizontal-tb"), ("direction", "ltr")):
        if frame.get(key) != style.get(key):
            box["declarations"] += ";" + key + ":" + style.get(key, initial)
    if "align-content" in style:
        box["declarations"] += ";align-content:" + style["align-content"]
    mode = style.get("writing-mode")
    if mode and (mode not in ("vertical-rl", "vertical-lr") or style.get("text-orientation") != "sideways"):
        raise ValueError("unsupported vertical line orientation")
    em = boxes.px(style.get("font-size", "16px"))
    box.update(vertical=bool(mode), vertical_rl=mode == "vertical-rl", rtl_lines=style.get("direction") == "rtl",
               hard_lines=text.count("\0")+1, text_em=em, visibility_hidden="visibility" in style)
    if style.get("font-family") == "Ahem":
        if style.get("line-height") != style.get("font-size"):
            raise ValueError("expected square Ahem")
    elif not style.keys() & {"font-family", "line-height"} and text in ("A", "A\0A"):
        box.update(paint_label=True, **{f"text_char_{i}": ord(c) for i, c in enumerate(text.replace("\0", " "))})
    else:
        raise ValueError("unsupported baseline font")
    if style.get("background-clip") not in (None, "content-box"):
        raise ValueError("unexpected background clip")
    diagram.stroke(box, style, False)
    diagram.put_color(box, "ink", [0, 0, 0])
    diagram.put_color(box, "content_fill" if "background-clip" in style else "fill",
                      reference.color(style.get("background-color", "")))
    return box


def _tree(nodes, styles, i, end, columns=False):
    style = styles[i]
    inline = style.get("display", "block") == "block"
    if (nodes[i]["tag"] != "div" or nodes[i]["text"].strip(reference.SPACE)
            or style.keys() - BASE - boxes.GRID - {"float"} or (inline and columns)
            or not inline and style.get("display") != "grid"
            or style.get("float") != (None if columns else "left")):
        raise ValueError("unexpected grid float")
    frame = boxes.dimensions(style, True)
    diagram.stroke(frame, style, True)
    if inline:
        frame.update(vertical="writing-mode" in style, strut=boxes.px(style.get("font-size", "16px")))
    children = []
    for j in range(i+1, end):
        n, s = nodes[j], styles[j]
        if n["tag"] == "br":
            if (n["parent"] != j-1 or nodes[j-1]["tag"] != "span" or s.get("display") != "inline"
                    or s.keys() - FONT - {"display", "visibility"}
                    or any(s.get(k) != styles[j-1].get(k) for k in FONT | {"visibility"})):
                raise ValueError("unexpected line break context")
            continue
        if (n["tag"] != "span" or n["parent"] != i or
                n["text"].count("\0") != len(n.get("offsets", ()))):
            raise ValueError("unexpected baseline child")
        children.append(_span(n, s, style, inline, columns))
    if not children or len(children) > 12:
        raise ValueError("unexpected number of baseline spans")
    margin = {side: boxes.px(style.get("margin-"+side, "0px")) for side in reference.SIDES}
    return case(nodes[i]["line"], "reftest", boxes.template(style), "baseline-inline" if inline else "baseline-grid",
                context=frame, children=children), margin


def _frames(source, styles):
    nodes = source["nodes"]
    starts = [j for j, n in enumerate(nodes) if n["parent"] == -1]
    for i, end in zip(starts, [*starts[1:], len(nodes)], strict=True):
        if nodes[i]["tag"] == "br":
            if end != i+1 or styles[i].get("clear") != "both" or styles[i].keys() - FONT - {"display", "clear"}:
                raise ValueError("unsupported float clear")
            yield None
        else:
            yield _tree(nodes, styles, i, end)


def _columns(source, styles, separate):
    host = styles[0]
    if (host.keys() - FONT - reference.BORDER - {"position", "height", "column-count", "margin-bottom"} or
            not {"height", "border-left-width", "border-right-width"} <= host.keys() or
            not re.search(r"\bcolumn-fill:\s*auto;", source["css"]) or host.get("position") != "relative" or
            not host.get("column-count", "").isdecimal() or int(host["column-count"]) < 2):
        raise ValueError("unsupported column host")
    gap = boxes.px(host.get("font-size", "16px"))
    width = 800 - sum(boxes.px(host[f"border-{d}-width"]) for d in ("left", "right"))
    context = dict(width=width, height=boxes.px(host["height"]), count=int(host["column-count"]), gap=gap)
    nodes = source["nodes"]
    starts = [j for j, n in enumerate(nodes) if n["parent"] == 0]
    if (len(starts) != (2 if separate else 1) or starts[0] != 1 or nodes[0]["text"].strip(reference.SPACE)
            or any(n["parent"] == -1 for n in nodes[1:])):
        raise ValueError("unexpected multicol children")
    children = []
    for i, end in zip(starts, [*starts[1:], len(nodes)], strict=True):
        tree, m = _tree(nodes, styles, i, end, columns=True)
        frame = tree["context"]
        if not {"border_left", "border_right"} <= frame.keys() or m["top"] != m["bottom"]:
            raise ValueError("unsupported multicol Grid margins or borders")
        frame.update(template=tree["declarations"], children=tree["children"], left_margin=m["left"],
                     top_margin=m["top"], width=(width+gap)/context["count"]-gap-m["left"]-m["right"]
                     - frame["border_left"]-frame["border_right"])
        children.append(frame)
    return case(nodes[0]["line"], "reftest", property="baseline-columns", children=children, context=context,
                underlying="separate" if separate else "continuous")


def requests(source, styles, ref, ref_styles, name):
    a, b = _styles(source, styles), _styles(ref, ref_styles)
    if "column-count" in a[0]:
        if a[0] != b[0]:
            raise ValueError("different multicol hosts")
        return [_columns(source, a, False) | dict(reference=name, reference_case=_columns(ref, b, True))]
    result = []
    for first, second in zip(_frames(source, a), _frames(ref, b), strict=True):
        if first is None and second is None:
            continue
        if not first or not second or first[1] != second[1] or min(first[1].values()) < 0:
            raise ValueError("different float flow")
        row, target = first[0], second[0]
        if row["property"] != "baseline-grid" or protocol.request(0, row) == protocol.request(0, target):
            raise ValueError("expected distinct baseline Grid queries")
        result.append(row | dict(reference=name, reference_case=target, baseline_index=len(result)))
    if not result:
        raise ValueError("empty baseline float set")
    return result


def compare_columns(row, value, references, paint):
    # Fractional columns and clipped strokes cannot use the solid-pixel
    # sampler. Demand identical ordered geometry and colors, byte for byte.
    try:
        target = row.get("reference_case", {})
        if (row.get("underlying") != "continuous" or target.get("underlying") != "separate"
                or len(references) != 1 or references[0][0] != "ok"
                or protocol.request(0, row) == protocol.request(0, target)):
            raise ValueError("missing independent fragmented reference")
        actual, expected = paint(value), paint(references[0][1])
        for commands in (actual, expected):
            if not commands or not any(g > 0 and w*h > 0 for _, _, w, h, _, g, _ in commands):
                raise ValueError("missing fragmented Grid backgrounds")
            if not all(0 <= x <= x+w < 800 and 0 <= y <= y+h < 600 and
                       all(0 <= v <= 255 and float(v).is_integer() for v in ink)
                       for x, y, w, h, *ink in commands):
                raise ValueError("invalid fragmented Grid paint")
        if actual != expected or value != references[0][1]:
            return dict(status="failed", actual=actual, expected_rectangles=expected)
        return dict(status="passed", comparison="identical clipped column commands", differing_pixels=0)
    except ValueError as error:
        return dict(status="failed", error=str(error))
