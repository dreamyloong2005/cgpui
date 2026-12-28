"""Text-bearing Grid sizing probes and their independent block controls."""
import re

from . import boxes, diagram, protocol, reference
from .parsing_cases import case
from .reftest_header import caption


def _paragraph(n, s):
    if (n["tag"] not in ("div", "span") or n.get("offsets")
            or s.keys() - reference.TEXT - boxes.ITEM - {"margin-top", "margin-left", "margin-right", "background-color"}
            or s.keys() & {"display", "font-family", "line-height", "order", "aspect-ratio"}
            or any(s.get(k, "auto") != "auto" for k in ("margin-left", "margin-right"))):
        raise ValueError("unsupported Grid prose style")
    source = re.sub(r"[ \t\r\n\f]+", " ", n["text"].strip(reference.SPACE))
    if (len(source) > 512 or not re.fullmatch(r"[A-Za-z0-9,]+(?:[ -][A-Za-z0-9,]+)*\.?", source)
            or not 0 < (em := boxes.px(s.get("font-size", "16px"))) <= 128):
        raise ValueError("expected a simple Latin paragraph")
    words = []
    for run in re.finditer(r" ?([A-Za-z0-9,]+[-.]?)", source):
        if len(run[1]) > 64:
            raise ValueError("excessive word length")
        words.append(dict(paint_label=True, word_space=run[0].startswith(" "), text_em=em,
                          **{f"text_char_{i}": ord(c) for i, c in enumerate(run[1])}))
    if not 1 <= len(words) <= 128:
        raise ValueError("unexpected paragraph length")
    para = boxes.dimensions(s)
    diagram.put_color(para, "ink", reference.color(s.get("color", "rgb(0, 0, 0)")))
    diagram.put_color(para, "fill", reference.color(s.get("background-color", "transparent")))
    if "ink_r" not in para or para.get("margin_top", 0) < 0:
        raise ValueError("overlapping or invisible prose")
    return dict(para, template="", children=words)


def _grid(nodes, styles, i, end):
    s = styles[i]
    if (s.get("display") != "grid" or s.keys() - {"display", "grid-template-columns", "background-color", "selected"}
            or not i+1 < end or nodes[i]["text"].strip() or nodes[i]["parent"] != -1
            or any(n["parent"] != i for n in nodes[i+1:end])):
        raise ValueError("expected a single text Grid")
    b = boxes.root_box(s, {})
    diagram.decorate(nodes[i], s, b, True)
    children = [_paragraph(nodes[j], styles[j]) for j in range(i+1, end)]
    return case(nodes[i]["line"], "reftest", boxes.template(s), "algorithm-prose", context=b, children=children)


def _nested(nodes, styles, flex):
    i = int(flex)
    if (len(nodes) != 3+i or [n["parent"] for n in nodes] != list(range(-1, 2+i))
            or any(n["text"].strip() or n["tag"] != "div" for n in nodes[:-1])
            or flex and styles[0] != {"display": "grid", "selected": True}):
        raise ValueError("unsupported outer sizing context")
    middle, grid, text = styles[i:]
    if (middle.get("display") != ("flex" if flex else None) or "max-width" not in middle
            or middle.keys() - {"display", "background-color", "max-width", "selected"} -
            {"padding-"+k for k in reference.SIDES}
            or grid.keys() - {"display", "align-items", "background-color", "selected"}
            or grid.get("display") != "grid" or grid.get("align-items") != "baseline"):
        raise ValueError("expected a nested baseline Grid")
    block = boxes.dimensions(middle)
    diagram.put_color(block, "fill", reference.color(middle.get("background-color", "transparent")))
    inner = dict(template=boxes.template(grid))
    diagram.put_color(inner, "fill", reference.color(grid.get("background-color", "transparent")))
    context = dict(width=784, flex_parent=flex, block_parent=not flex)
    return case(nodes[0]["line"], "reftest", boxes.template(styles[0]) if flex else "", "algorithm-prose",
                context=context, children=[block, inner, _paragraph(nodes[-1], text)])


def _pair(row, target, ref):
    if protocol.request(0, row) == protocol.request(0, target):
        raise ValueError("indistinguishable paragraph controls")
    return row | dict(reference_case=target, reference=ref)


def requests(nodes, styles, other, css, name):
    if nodes[0]["tag"] == "h1":
        if len(nodes) != len(other) or [n["parent"] for n in nodes] != [n["parent"] for n in other]:
            raise ValueError("different prose gallery structures")
        rows, i = [], 0
        while i < len(nodes):
            n, r = nodes[i], other[i]
            if n["parent"] != -1 or n["tag"] != r["tag"]:
                raise ValueError("unpaired prose sections")
            if n["tag"] in ("h1", "p"):
                if (n["text"] != r["text"] or not n["text"].strip() or styles[i] != css[i] or styles[i].keys() -
                        {"font-size", "font-weight", "margin-top", "margin-bottom", "selected"}):
                    raise ValueError("different prose headings")
                i += 1
                continue
            if (i+1 >= len(nodes) or css[i].keys() != {"selected"} or r["text"].strip()
                    or css[i+1].keys() - reference.TEXT - {"background-color"}):
                raise ValueError("unexpected prose block control")
            row = _grid(nodes, styles, i, i+2)
            target = case(r["line"], "reftest", property="algorithm-prose", context=dict(plain_block=True, width=784),
                          children=[_paragraph(other[i+1], css[i+1])])
            rows.append(_pair(row, target, name))
            i += 2
        return rows
    if styles[0].get("display") == "grid":
        return [_pair(_nested(nodes, styles, True), _nested(other, css, False), name)]
    header, start = caption(nodes, styles)
    if (header, start) != caption(other, css):
        raise ValueError("different introductory text")
    return [_pair(_grid(nodes, styles, start, len(nodes)), _grid(other, css, start, len(other)), name)]
