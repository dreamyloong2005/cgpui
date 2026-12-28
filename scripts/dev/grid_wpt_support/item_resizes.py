"""An inline Grid with two orthogonal atoms or a Grid with percentage margins."""
from hashlib import sha256
import re

from . import boxes, cascade, diagram, glyph_paint, reference, reftest_edges, viewport
from .parsing_cases import case
from .reftest_header import caption, stylesheet

VERTICAL = "grid-items/grid-size-with-orthogonal-child-"
MARGIN = "grid-items/percentage-margin-dynamic.html"
CHANGE = VERTICAL + "dynamic.html"
REF = "../reference/ref-filled-green-100px-square-only.html"
DIGEST = {
    VERTICAL + "001.html": "b476b280e8c56a585d644c01013ce6d9d496319c725f06f9b34dae1466f75584",
    VERTICAL + "002.html": "b93fc45f3625d27ba03f17936372488443f5b3b8e238bc2098ae11bac3abc419",
    CHANGE: "44aebb02e29b88c7bb679ae0417ffc82a3d2c965918e4801e7e8e81642c2918c",
    MARGIN: "b2c3a35a1a56f4c56a8a2d7e21fd47b9010a77cb2185638bf2132b0644352023",
}
_SCRIPT = re.compile(r"\s*document\.body\.offsetTop;\s*document\.getElementById\('target'\)"
                     r"\.style\.height\s*=\s*'([1-9]\d{0,2}px)';\s*")


def source(grid, name):
    path = grid / name
    if name != REF and sha256(path.read_bytes()).hexdigest() != DIGEST.get(name):
        raise ValueError("unreviewed item resize")
    doc = reftest_edges.Document(path, grid)
    dynamic = name in (MARGIN, CHANGE)
    if (doc.stack or doc.loose_text or doc.special or doc.document_attrs or doc.executable != dynamic
            or len(doc.scripts) != int(dynamic) or doc.scripts_seen != int(dynamic)):
        raise ValueError("unexpected resize program")
    result = dict(selector="*", css=stylesheet(doc.css), nodes=doc.nodes, images=[], check_wrapper=True)
    if dynamic:
        change = _SCRIPT.fullmatch(doc.scripts[0])
        if not change or [i for i, n in enumerate(doc.nodes) if n["attrs"].get("id") == "target"] != [1]:
            raise ValueError("expected one literal height write after offsetTop")
        result["new_height"] = boxes.px(change[1])
    return result


def _vertical(nodes, styles):
    item, *atoms = nodes[2:]
    style = styles[2]
    mode = style.get("writing-mode")
    if (mode not in ("vertical-lr", "vertical-rl") or len(atoms) != 2 or
            item["text"].strip() or len(item.get("offsets", ())) != 2 or
            style.keys() - {"width", "height", "selected", "line-height", "writing-mode"} or
            style.get("line-height") not in (None, "0px")):
        raise ValueError("unexpected orthogonal item")
    b = boxes.dimensions(style)
    start, end = item["offsets"]
    b.update(declarations="writing-mode:" + mode, vertical=True, vertical_rl=mode == "vertical-rl",
             atom_space=end != start)
    for i, (node, props) in enumerate(zip(atoms, styles[3:], strict=True)):
        if (node["parent"] != 2 or node["tag"] != "span" or node["text"] or
                props.get("display") != "inline-block" or props.get("writing-mode") != mode or
                props.keys() - {"width", "height", "selected", "line-height", "writing-mode", "display"}):
            raise ValueError("unsupported vertical atom")
        w, h = (boxes.px(props.get(k, "")) for k in ("width", "height"))
        if min(w, h) <= 0 or w != b.setdefault("line_height", w):
            raise ValueError("expected two equal block extents")
        b[f"word_{i}"] = h
    return b


def _margin(node, style):
    edges = {"margin-" + side for side in reference.SIDES}
    if (style.keys() - edges - {"border-"+side+"-color" for side in reference.SIDES} - {"color", "selected"}
            or any(not style.get(k, "").endswith("%") for k in edges)):
        raise ValueError("unexpected margin item")
    b = boxes.dimensions(style) | glyph_paint.label(node["text"], style)
    diagram.put_color(b, "ink", reference.color(style["color"]))
    return b


def pair(grid, name, ref, browser):
    if ref != REF:
        raise ValueError("unexpected resize reference")
    doc, golden = source(grid, name), source(grid, ref)
    nodes = doc["nodes"]
    a, b = cascade.computed_styles([doc, golden], browser)
    if len(b) != 2 or len(a) != (3 if name == MARGIN else 5) or len(a) != len(nodes) or len(golden["nodes"]) != 2:
        raise ValueError("unexpected resize tree")
    for styles in (a, b):
        if styles[0].get("wrapper") != [{}, {}] or viewport.origin(styles, diagram=True) is not False:
            raise ValueError("unexpected resize viewport")
    title, i = caption(nodes, a)
    other, j = caption(golden["nodes"], b)
    frame, target = a[1], b[1]
    if (title != other or i != 1 or j != 1 or
            [n["tag"] for n in nodes[:3]] != ["p", "div", "div"] or nodes[2]["parent"] != 1 or
            nodes[1]["text"].strip() or golden["nodes"][1]["tag"] != "div" or golden["nodes"][1]["text"] or
            target.keys() != {"width", "height", "selected", "background-color"} or
            frame.keys() - {"width", "height", "grid-template-rows", "selected", "display", "background-color"} or
            frame.get("display") != ("grid" if name == MARGIN else "inline-grid")):
        raise ValueError("unexpected resize diagram")
    root = boxes.root_box(frame, {})
    if "new_height" in doc:
        root.update(before=root.pop("height", 0), after=doc["new_height"])
    diagram.decorate(nodes[1], frame, root, True)
    item = _margin(nodes[2], a[2]) if name == MARGIN else _vertical(nodes, a)
    rect = boxes.dimensions(target, True)
    diagram.decorate(golden["nodes"][1], target, rect, True)
    control = case(golden["nodes"][1]["line"], "reftest", property="item-block", context=rect)
    return case(nodes[1]["line"], "reftest", boxes.template(frame), "item-resize", context=root, children=[item],
                reference=ref, reference_case=control)
