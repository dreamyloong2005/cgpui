"""Per-float positioning panels with orthogonal, bidi and Ahem content."""
from . import boxes, diagram, protocol, reference
from .parsing_cases import case

WRITING = "abspos/grid-positioned-children-writing-modes-001.html"
SIZING = "abspos/positioned-grid-items-sizing-001.html"
NAMES = {WRITING, SIZING}
FONT = {"font-size": "10px", "line-height": "10px", "font-family": "Ahem"}
AXES = {"writing-mode", "direction"}
EXTERNAL = {"float"} | {"margin-"+d for d in reference.SIDES}
BLOCK = {"selected", "width", "height", "background-color"} | AXES
EDGES = {"padding-"+d for d in reference.SIDES} | reference.BORDER


def _panel(nodes, styles, k, count):
    part, css = nodes[k:k+count], styles[k:k+count]
    if ([n["parent"] for n in part] != [-1]+[k]*(count-1)
            or any(n["tag"] != "div" for n in part) or part[0]["text"].strip(reference.SPACE)
            or css[0].get("float") != "left" or css[0].get("writing-mode") not in (None, "vertical-lr", "vertical-rl")
            or css[0].get("direction") not in (None, "rtl")):
        raise ValueError("unknown writing-mode panel")
    for n, s in zip(part[1:], css[1:], strict=True):
        if any(s.get(key) != css[0].get(key) for key in AXES):
            raise ValueError("unexpected orthogonal grid item")
        if n["text"].strip(reference.SPACE) and any(s.get(key) != val for key, val in FONT.items()):
            raise ValueError("expected square Ahem metrics")
    return part, [{key: v for key, v in css[0].items() if key not in EXTERNAL}, *css[1:]]


def _grid(nodes, styles):
    root = styles[0]
    if root.get("display") != "grid" or set(reference.SIDES) & root.keys():
        raise ValueError("unexpected grid host")
    context = boxes.root_box(root, {})
    diagram.decorate(nodes[0], root, context, True)
    items = []
    for n, s in zip(nodes[1:], styles[1:], strict=True):
        box = boxes.dimensions(s)
        if text := n["text"].strip(reference.SPACE):
            box.update(boxes.text_run(text, s), rtl_lines=s.get("direction") == "rtl")
        diagram.decorate(n, {k: v for k, v in s.items() if k != "direction"}, box, False)
        items.append(box)
    return case(nodes[0]["line"], "reftest", boxes.template(root),
                property="grid-panel", context=context, children=items)


def _block(nodes, styles):
    root, child = styles
    if (root.keys()-BLOCK-EDGES or child.keys()-BLOCK-FONT.keys() or nodes[1]["text"] != "XX"
            or not all({"width", "height", "background-color"} <= s.keys() for s in styles)):
        raise ValueError("expected simple writing-mode reference")
    mode, rtl = root.get("writing-mode"), root.get("direction") == "rtl"
    right, bottom = mode == "vertical-rl" or (not mode and rtl), mode and rtl
    b = [reference.length(root.get(f"border-{d}-width", "0px")) for d in reference.SIDES]
    t, r, low, l = [v+reference.length(root.get("padding-"+d, "0px")) for d, v in zip(reference.SIDES, b, strict=True)]
    w, h = (reference.length(root[k]) for k in ("width", "height"))
    u, v = (reference.length(child[k]) for k in ("width", "height"))
    if any(child.get(key) != val for key, val in FONT.items()):
        raise ValueError("expected Ahem reference font")
    em = reference.length(child["font-size"])
    advance = len(nodes[1]["text"])*em
    gw, gh = (em, advance) if mode else (advance, em)
    if not (gw <= u <= w and gh <= v <= h):
        raise ValueError("overflow in writing-mode reference")
    x, y = l+(w-u if right else 0), t+(h-v if bottom else 0)
    frame = [w+l+r, h+t+low]
    layers = reference.frame(root, 0, 0, *frame, b)+reference.frame(child, x, y, u, v, [0]*4)
    layers.append([x+(u-gw if right else 0), y+(v-gh if bottom else 0), gw, gh, 0, 0, 0])
    return dict(expected_frame=frame, expected_rectangles=layers)


def panels(nodes, styles, ref, css, name, path):
    count, a, b = (12, 3, 2) if path == WRITING else (6, 5, 5)
    if len(nodes) != count*a or len(ref) != count*b:
        raise ValueError("missing positioning panel")
    rows = []
    for p in range(count):
        left, right = styles[p*a], css[p*b]
        if (any(left.get(key) != right.get(key) for key in EXTERNAL | EDGES | AXES | {"width", "height"})
                or any(reference.length(left.get(key, "0px")) < 0 for key in EXTERNAL-{"float"})
                or left.get("position") != "relative"):
            raise ValueError("mismatched positioning panels")
        source, target = _panel(nodes, styles, p*a, a), _panel(ref, css, p*b, b)
        row = _grid(*source)
        if path == WRITING:
            if (source[0][1]["text"].strip(reference.SPACE) or source[0][2]["text"] != "XX"
                    or source[1][2].get("position") != "absolute"):
                raise ValueError("missing positioned Ahem word")
            row.update(_block(*target))
        else:
            if any(not n["text"].strip(reference.SPACE) for n in source[0][1:]+target[0][1:]):
                raise ValueError("missing positioned sizing text")
            other = _grid(*target)
            if (any(not v.get("absolute") for v in row["children"]) or any(v.get("absolute") for v in other["children"])
                    or protocol.request(0, row) == protocol.request(0, other)):
                raise ValueError("expected in-flow sizing comparison")
            row.update(reference_case=other, compare_baseline=False)
        rows.append(row | dict(panel_index=p, reference=name))
    return rows
