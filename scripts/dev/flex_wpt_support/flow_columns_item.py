"""Balanced paragraph as a flex item vs. block flow with auto margins."""
import re

from .geometry_boxes import native_box, pixels
from .reference_blocks import BODY_WIDTH
from .reference_pixels import compare_ink
from .square_boxes import color


def _panel(doc, styles, control):
    host, item = doc.nodes
    outer, inner = styles
    if (host["tag"] != "div" or host["text"].strip() or item["parent"] != 0 or item["tag"] != "p" or
            any(n["attrs"] for n in doc.nodes) or outer.get("wrapper") != [{}, {}]):
        raise ValueError("expected one unstyled wrapper and paragraph")
    if (outer.keys() - {"wrapper", "display", "justify-content", "background-color", "selected"} or
            inner.keys() - {"width", "font-family", "font-size", "column-count", "margin-left",
                            "margin-right", "background-color", "selected"}):
        raise ValueError("unexpected column styles")
    if control:
        if (outer.keys() & {"display", "justify-content"} or
                not inner.get("margin-left") == inner.get("margin-right") == "auto"):
            raise ValueError("expected ordinary auto margins")
    elif outer.get("display") != "flex" or inner.keys() & {"margin-left", "margin-right"}:
        raise ValueError("expected one horizontal flex item")
    # CSSOM input omits column-rule. Accept only the isolated solid rule;
    # the initial normal column gap on these multicol elements is 1em.
    css = doc.css[0]
    rules = re.findall(r"([^{}]+)\{([^{}]*)\}", css)
    if ([k.strip() for k, _ in rules] != ["div", "p"] or css.count("column-") != 1 or
            not re.search(r"(?:^|;)\s*column-rule\s*:\s*1em\s+solid\s+lime\s*;", rules[1][1])):
        raise ValueError("unsupported column rule")
    family = inner["font-family"].lower()
    count = int(inner["column-count"])
    width = pixels(inner["width"])
    em = pixels(inner.get("font-size", "16px"))
    if (family not in {"ahem", "monospace"} or doc.ahem != (family == "ahem") or count != 2 or
            not 0 < width < BODY_WIDTH or not re.fullmatch(r"[a-z\s]+", item["text"])):
        raise ValueError("unsupported column font, count, width or text")
    style = {k: v for k, v in inner.items() if k not in ("column-count", "margin-left", "margin-right")}
    b = native_box(item, style, outer, False)
    b.update(text_column_count=count, text_column_gap=em, text_column_width=width)
    colors = [color(css["background-color"]) for css in styles]
    text = [" ".join(item["text"].split()), family, em]
    return b, colors, text


def build(test, target, styles, ref):
    item, colors, text = _panel(test, styles, False)
    block, other, label = _panel(target, ref, True)
    if text != label:
        raise ValueError("different column text or font")
    host = native_box(test.nodes[0], styles[0], {}, True)
    host.update(available_width=BODY_WIDTH, children=[item])
    return dict(boxes=[host, dict(block, measure_text=True)], colors=colors, control_colors=other, text=text,
                surface=dict(document_item="columns"))


def _paint(bounds, paragraph, colors, em):
    x, y, w, h = paragraph
    if min(w, h) <= 0 or w <= em:
        raise ValueError("missing column text")
    return [[*bounds, colors[0]], [*paragraph, colors[1]], [x+(w-em)/2, y, em, h, 0x00FF00]]


def compare(case, results):
    (outer, item), ((_, _, width, height),) = results
    em = case["text"][2]
    block = [(BODY_WIDTH-width)/2, 0, width, height]
    target = _paint([0, 0, BODY_WIDTH, height], block, case["control_colors"], em)
    ink = _paint(outer, item, case["colors"], em)
    verdict = compare_ink(dict(expected=target), ink)
    # Equal text, font, count, gap and column boxes imply the same line
    # breaks and origins. Don't substitute colored rectangles for letters.
    if any(abs(a-b) > 1/64 for a, b in zip(item, block, strict=True)):
        verdict.update(status="failed", reason="different column text placement")
    return dict(verdict, bounds=results, reference_ink=target)
