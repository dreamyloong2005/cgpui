"""Baseline probes whose line strut or replaced content must survive native layout."""
import re

from . import alignment_descenders, alignment_exports, alignment_gutters, alignment_inline, alignment_root
from . import backdrop, boxes, diagram, glyph_paint, protocol, reference
from .reftest_header import caption

PATH = re.compile(r"alignment/(?:grid-(?:align-baseline-005|justify-baseline-001|self-alignment-baseline-gfc-001)|"
                  r"grid-container-baseline-(?:inline-block-first|item-without-baseline)-001|"
                  r"grid-(?:gutters-01[34]|content-distribution-029)|"
                  r"grid-baseline-(?:align-cycles|align|justify)-001|"
                  r"grid-(?:inline-baseline|baseline-00[23])|"
                  r"self-baseline/grid-self-baseline-(?:008|changes-grid-area-size-0(?:06|1[0-2])))\.html")


def _vertical(nodes, css):
    if ([n["parent"] for n in nodes] != [-1, 0, 1, 0, 3] or
            [n["tag"] for n in nodes] != ["div", "div", "br", "div", "br"]):
        raise ValueError("expected a pair of vertical lines")
    tree, styles = [nodes[0]], [css[0]]
    labels = []
    for i in (1, 3):
        s = css[i]
        text = nodes[i]["text"]
        if (s.get("writing-mode") not in ("vertical-rl", "vertical-lr") or
                s.get("direction") != "rtl" or "line-height" in s or
                not re.fullmatch("[A-Za-z]+\0[A-Za-z]+", text) or nodes[i+1]["text"] or
                css[i+1] != {k: v for k, v in s.items() if k in ("selected", "direction", "writing-mode", "font-size")}
                | {"display": "inline"}):
            raise ValueError("unexpected hard break in a vertical run")
        label = glyph_paint.label(text.replace("\0", " "), {k: v for k, v in s.items()
                                                            if k not in ("direction", "writing-mode")})
        labels.append(label | dict(vertical=True, vertical_rl=s["writing-mode"] == "vertical-rl",
                                   break_after=1, rtl_lines=True))
        styles.append(s)
        tree.append(dict(nodes[i], text=""))
    row = diagram.request(tree, styles, 0)
    for child, label, s in zip(row["children"], labels, styles[1:], strict=True):
        child.update(label)
        diagram.put_color(child, "ink", reference.color(s.get("color", "rgb(0, 0, 0)")))
    return row | dict(property="alignment-grid")


def _flex(nodes, styles, control):
    root = styles[0]
    if (root.get("display") != "flex" or root.get("align-items") != "baseline" or
            root.keys()-reference.TEXT-{"align-items"} or
            [n["parent"] for n in nodes] != ([-1, 0, 0] if control else [-1, 0, 0, 2]) or
            styles[2].get("align-self") != "baseline" or
            not control and styles[2].get("display") != "grid" or
            any(n["text"].strip(reference.SPACE) != "X" or s.get("font-family") != "Ahem"
                for n, s in ((nodes[1], styles[1]), (nodes[-1], styles[-1]))) or
            sum(reference.length(s.get("font-size", "16px")) for s in [styles[1], styles[-1]]) > 800):
        raise ValueError("expected a nonshrinking baseline pair")
    # Only the child tree is a Grid input. The host itself places the
    # two items using their measured first baselines on a single line.
    row = diagram.request(nodes, [root | {"display": "grid"}, *styles[1:]], 0, flush=True)
    row["context"]["text_control"] = control
    return row | dict(property="alignment-flex-pair")


def _canvases(nodes, css, ref, other):
    if (any(n["text"].strip(reference.SPACE) for n in nodes+ref) or
            [n["parent"] for n in nodes] != [-1, 0, 0, 0, 3, 3, 0, 6, 6] or
            any(s.get("line-height") != "0px" for s in css) or
            any(n["tag"] != ("div" if i in (0, 3, 6) else "canvas") for i, n in enumerate(nodes)) or
            any(css[i].keys()-{"width", "line-height", "selected"} for i in (3, 6))):
        raise ValueError("expected two full-width inline canvas stacks")
    for i in (4, 5, 7, 8):
        if (css[i].get("display") != "inline" or css[i].get("width") != "100%" or
                css[i].keys()-{"display", "width", "selected", "line-height", "overflow-x", "overflow-y",
                               "background-color", "aspect-ratio"}):
            raise ValueError("unsupported inline canvas sizing")
    subset = (0, 1, 2, 3, 6)
    row = diagram.request([nodes[i] for i in subset], [css[i] for i in subset], 0)
    for i, host in zip((3, 6), row["children"][2:], strict=True):
        children = []
        for j in (i+1, i+2):
            child = boxes.dimensions(css[j]) | nodes[j]["image"]
            diagram.decorate(nodes[j], css[j], child, False)
            children.append(child)
        host.update(canvas_lines=True, children=children)
    x, ink = 0, []
    for n, s in zip(ref, other, strict=True):
        if (n["tag"] != "div" or n["parent"] != -1 or s.get("float") != "left" or
                s.keys()-{"float", "width", "height", "margin-top", "background-color", "selected"}):
            raise ValueError("unsupported canvas reference float")
        y = reference.length(s.get("margin-top", "0px"))
        w, h = (reference.length(s.get(k, "0px")) for k in ("width", "height"))
        ink.extend(reference.frame(s, x, y, w, h, [0]*4))
        x += w
    if not ink or x > 784:
        raise ValueError("empty or wrapped canvas reference")
    return row | dict(property="alignment-grid", expected_rectangles=ink)


def _break(nodes, css, i):
    if ([n["tag"] for n in nodes[i:]] != ["div", "canvas", "div", "br"] or
            [n["parent"] for n in nodes[i:]] != [-1, i, i, i+2] or
            nodes[-2]["text"] != "\0" or css[-1] != {"display": "inline", "selected": True} or
            css[-2].keys()-{"height", "background-color", "selected"}):
        raise ValueError("expected a default-font hard break")
    row = diagram.request([*nodes[:-2], dict(nodes[-2], text="")], css[:-1], i)
    row["children"][1]["empty_break"] = True
    return row | dict(property="alignment-grid")


def _cycle(nodes, css):
    if ([n["parent"] for n in nodes] != [-1, 0, 0] or css[0].get("display") != "inline-grid" or
            any(n["tag"] != "div" or n["text"].strip(reference.SPACE) != "X" for n in nodes[1:]) or
            any(s.keys() & {"position", "vertical-align", "direction"} for s in css)):
        raise ValueError("expected two single-glyph cycle probes")
    root = dict(css[0])
    margins = [reference.length(root.pop("margin-"+side, "0px")) for side in reference.SIDES]
    if any(v < 0 or v % 1 for v in margins):
        raise ValueError("unexpected cycle panel margins")
    row = diagram.request(nodes, [root, *css[1:]], 0)
    for item, style in zip(row["children"], css[1:], strict=True):
        # Content start is the natural block-flow origin. Only forward
        # alignment into a baseline sharing group when actually specified.
        if style.get("align-content") == "baseline":
            item["declarations"] += ";align-content:baseline"
        elif style.get("align-content") not in ("start", None):
            raise ValueError("unexpected block content alignment")
    return row | dict(property="grid-panel", compare_baseline=True), margins


def _cycles(nodes, css, i, ref, other, j, name):
    rows = []
    for a, b in zip(alignment_exports._parts(nodes, css, i), alignment_exports._parts(ref, other, j), strict=True):
        if a[0][0]["tag"] == "br":
            if (len(a[0]) != 1 or len(b[0]) != 1 or b[0][0]["tag"] != "br" or a[1] != b[1] or
                    a[1][0] != {"display": "inline", "selected": True}):
                raise ValueError("unpaired panel break")
            continue
        row, margins = _cycle(*a)
        target, match = _cycle(*b)
        if (margins != match or a[0][0].get("space_before") != b[0][0].get("space_before") or
                protocol.request(0, row) == protocol.request(0, target)):
            raise ValueError("missing distinct cycle control or different line context")
        rows.append(row | dict(panel_index=len(rows), reference=name, reference_case=target))
    return rows


def requests(doc, css, target, other, name, flush, wrappers):
    nodes, ref = doc["nodes"], target["nodes"]
    if wrappers[0] != wrappers[1] or not isinstance(flush, bool):
        raise ValueError("different alignment wrappers")
    if css[0].get("display") == "flex" and flush:
        row, target = _flex(nodes, css, False), _flex(ref, other, True)
    elif wrappers[0] != [{}, {}]:
        raise ValueError("expected default body line strut")
    elif css[0] == {"selected": True}:
        return alignment_inline.horizontal(nodes, css, ref, other, name)
    elif nodes[0]["tag"] == "p":
        head, i = caption(nodes, css)
        if css[i].get("text-orientation") == "sideways":
            return alignment_inline.sideways(nodes, css, ref, other, name)
        if "float" in css[i]:
            return [alignment_gutters.request(nodes, css, ref, other, name)]
        if css[i].get("display", "block") == "block" and "position" not in css[i]:
            return alignment_exports.requests(doc, css, target, other, name)
        if css[i].get("display") == "grid":
            return [alignment_root.request(doc, css, ref, other, name)]
        other_head, j = caption(ref, other)
        if other_head != head:
            raise ValueError("different baseline caption")
        if css[i].get("display") == other[j].get("display") == "inline-grid":
            return _cycles(nodes, css, i, ref, other, j, name)
        if css[i].get("display") == "inline-grid" and other[j].get("display") == "inline-block":
            return alignment_descenders.requests(nodes, css, i, ref, other, j, name)
        if css[i].get("position") == "absolute":
            tree, styles, start, layers = backdrop.peel(nodes, css, i, baseline_host=True)
            if not layers or styles[start].get("display") != "inline-grid" or "vertical-align" in styles[start]:
                raise ValueError("missing inline baseline backdrop")
            row = diagram.request(tree, styles, start) | dict(backdrop=layers)
        else:
            row = _break(nodes, css, i)
        row["context"]["body_strut"] = True
        return [row | dict(reference=name, expected_rectangles=reference.rectangles(ref, other))]
    elif nodes[1]["tag"] == "canvas":
        return [_canvases(nodes, css, ref, other) | dict(reference=name)]
    else:
        row, target = _vertical(nodes, css), _vertical(ref, other)
    if protocol.request(0, row) == protocol.request(0, target):
        raise ValueError("indistinguishable baseline controls")
    return [row | dict(reference=name, reference_case=target)]
