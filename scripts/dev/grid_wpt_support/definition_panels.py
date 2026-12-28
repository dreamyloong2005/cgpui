"""Floated fit-content row comparisons and nested percentage row panels."""
from hashlib import sha256
import re
import struct

from . import boxes, cascade, diagram, protocol, reference, viewport
from .parsing_cases import case
from .reftest_header import DiagramFixture, caption, stylesheet
from .reftest_sources import source

FIT = "grid-definition/grid-template-rows-fit-content-001.html"
NESTED = "grid-definition/grid-item-grid-container-percentage-rows-002.html"
_NESTED_SOURCES = (
    "f9807d1e763e4cb4c00ccc82c920f0b217e318ca549fc231c5c39e4b03452338",
    "479c07029a071dd17ce5a2581768dd64f9726fc3d0fa61f392c073a0e3a7e1be",
)


class _FitRows(DiagramFixture):
    def handle_endtag(self, tag):
        # HTML ignores the stray closing div with no div in scope.
        if tag == "div" and not self.stack and not self.special and self.getpos() == (147, 0):
            return
        super().handle_endtag(tag)


def _fit(path, grid):
    if sha256(path.read_bytes()).hexdigest() != "50538462e9cdc780a6ef6126cbace8a548d6c0ffed8d6307a39197f470e34568":
        raise ValueError("unreviewed malformed fit-content tree")
    f = _FitRows(path, grid)
    if f.stack or f.special or f.executable or f.loose_text:
        raise ValueError("invalid fit-content tree")
    return dict(nodes=f.nodes, css=stylesheet(f.css), selector="*", check_wrapper=True)


def _floats(nodes, css):
    starts = [i for i, n in enumerate(nodes) if i and n["parent"] == -1]
    for i, stop in zip(starts, starts[1:]+[len(nodes)], strict=True):
        if nodes[i]["tag"] == "br":
            if stop != i+1 or css[i] != {"display": "inline", "clear": "both", "selected": True}:
                raise ValueError("unexpected clearing break")
            yield None
            continue
        s = dict(css[i])
        if (s.pop("float", "") != "left" or s.get("display") != "grid" or
                not {"height", "width", "padding-left", "margin-right"} <= s.keys() or
                any(n["parent"] != i for n in nodes[i+1:stop])):
            raise ValueError("unexpected floated panel")
        tree = [nodes[i], *(dict(n, parent=0) for n in nodes[i+1:stop])]
        right = boxes.px(s.pop("margin-right"))
        row = diagram.request(tree, [s, *css[i+1:stop]], 0)
        yield right, row | dict(property="grid-panel")


def _fit_pairs(test, a, other, b, ref):
    rows = []
    for left, right in zip(_floats(test, a), _floats(other, b), strict=True):
        if left is None and right is None:
            continue
        if (not left or not right or left[0] != right[0] or
                protocol.request(0, left[1]) == protocol.request(0, right[1])):
            raise ValueError("unpaired fit-content panels")
        rows.append(left[1] | dict(reference_case=right[1], reference=ref, panel_index=len(rows),
                                   compare_baseline=False))
    return rows


def _columns(nodes, styles):
    font = {"font-family": "Ahem", "line-height": "10px", "font-size": "10px", "selected": True}
    panel, column = 0, -1
    for i, node in enumerate(nodes[1:], 1):
        if node["parent"] == -1:
            if (styles[i] != {"selected": True, "float": "left", "width": "250px"}
                    or node["text"].strip(reference.SPACE) or node["tag"] != "div"):
                raise ValueError("expected a fixed column")
            column = i
        elif node["parent"] == column:
            root, grid, item = nodes[i:i+3]
            if (any(n["tag"] != "div" for n in (root, grid, item)) or grid["parent"] != i or
                    item["parent"] != i+1 or root["text"].strip() or grid["text"].strip() or
                    item["text"] not in ("", "X X\0XX") or not font.items() <= styles[i+2].items() or
                    len(grid["offsets"]) != 1 or len(root["offsets"]) != 1):
                raise ValueError("unexpected percentage grid nesting")
            if item["text"] and (item["offsets"] != [3] or nodes[i+3]["tag"] != "br" or
                                 nodes[i+3]["parent"] != i+2 or styles[i+3] != font | {"display": "inline"}):
                raise ValueError("unsupported percentage grid text")
            panel += 1
            yield column, root["line"], item["text"], grid["attrs"].get("style", ""), styles[i:i+3]
    if panel != 8:
        raise ValueError("expected eight percentage panels")


def _native(line, text, styles):
    root, grid, item = styles
    if root["display"] != "grid" or grid["display"] != "grid":
        raise ValueError("expected nested Grid containers")
    context = boxes.dimensions(root, True)
    diagram.stroke(context, root, True)
    child = boxes.dimensions(item)
    if text:
        child.update(boxes.text_run(text, item), glyph_r=0, glyph_g=0, glyph_b=0)
    inner = dict(boxes.dimensions(grid), template=boxes.template(grid), children=[child])
    for box, s in zip((context, inner, child), styles, strict=True):
        diagram.put_color(box, "fill", reference.color(s["background-color"]))
    return case(line, "reftest", boxes.template(root), "grid-panel", context=context, children=[inner])


def _height(value, basis, em):
    if value == "auto":
        return 2*em
    return boxes.external_limit(value, basis) if value.endswith("%") else boxes.px(value)


def _blocks(text, authored, styles):
    outer, inner, leaf = styles
    border = t, r, b, l = [boxes.px(outer["border-"+d+"-width"]) for d in reference.SIDES]
    w, h = (boxes.px(outer[k]) for k in ("width", "height"))
    size = [w+l+r, h+t+b]
    result = reference.frame(outer, 0, 0, *size, border)
    em = boxes.px(leaf["font-size"])
    basis = h
    for s in (inner, leaf):
        value = s.get("height", "auto")
        if value == "auto" and not text:
            raise ValueError("unknown block height")
        if s is inner and "calc(" in authored:
            # CSSOM rounds thirds in the computed strings. Evaluate the
            # actual reference expression in native float precision, then
            # serialize like paint_commands (max_digits10 for float).
            expr = re.fullmatch(r"height: calc\((\d+(?:px|%)) \* \((\d+)/(\d+)\)\)", authored)
            if not expr or not int(expr[3]):
                raise ValueError("unsupported reference percentage expression")
            basis = _height(expr[1], basis, em)*int(expr[2])/int(expr[3])
        else:
            basis = _height(value, basis, em)
        basis = struct.unpack("<f", struct.pack("<f", basis))[0]
        result.extend(reference.frame(s, l, t, w, float(format(basis, ".9g")), [0]*4))
    if text:
        # Two Ahem lines, an inter-word space on the first, then a hard break.
        result += [[l+em*x, t+em*y, em*count, em, 0, 0, 0] for x, y, count in [(0, 0, 1), (2, 0, 1), (0, 1, 2)]]
    return dict(expected_frame=size, expected_rectangles=result)


def requests(grid, name, ref, browser):
    if ref != name.replace(".html", "-ref.html"):
        raise ValueError("unexpected percentage or fit-content match")
    # Only the reviewed single-child block chains and Ahem runs below can
    # be compared without a general block and inline formatting context.
    if name != FIT and (name != NESTED or
                        tuple(sha256((grid/n).read_bytes()).hexdigest() for n in (name, ref)) != _NESTED_SOURCES):
        raise ValueError("unreviewed percentage panel source")
    test, other = (_fit if name == FIT else source)(grid/name, grid), source(grid/ref, grid)
    a, b = cascade.computed_styles([test, other], browser)
    test, other = test["nodes"], other["nodes"]
    if (any(viewport.origin(s, diagram=True) is not False for s in (a, b)) or
            caption(test, a) != caption(other, b) or caption(test, a)[1] != 1):
        raise ValueError("unexpected panel viewport or caption")
    if name == FIT:
        return _fit_pairs(test, a, other, b, ref)
    rows = []
    pairs = zip(_columns(test, a), _columns(other, b), strict=True)
    for (column, line, text, _, styles), (c, _, content, authored, css) in pairs:
        if column != c or text != content or styles[0]["margin-bottom"] != css[0]["margin-bottom"]:
            raise ValueError("mismatched percentage row host")
        row = _native(line, text, styles) | _blocks(content, authored, css)
        rows.append(row | dict(reference=ref, panel_index=len(rows), exact_block_commands=True))
    return rows
