"""Replay small, reviewed DOM edits on retained native Grid trees."""
from hashlib import sha256
import re

from . import boxes, cascade, diagram, reference, viewport
from .parsing_cases import case
from .reftest_header import DiagramFixture, caption, stylesheet
from .reftest_sources import source

SOURCES = {
    "grid-with-content-dynamic-display-001.html": "6cd26d8f8c6e2fb95a90d0a96202a0889f0de1b21bc7311fd347da713faf371d",
    "grid-with-content-dynamic-display-002.html": "97bc5174e659f3404f9bfe91b830cd084bfccd4c53c400526d7ad332ef822e2a",
    "whitespace-reattach.html": "8d7a9198e3e27d8eafa27a5494fb5243d1c39bd78c3fae2a151a990a9ce2af18",
    "chrome-bug-001.html": "85d8177892515454cd01d94b19c8219a5ea2b2af92111bb695f9402547b44604",
    "dynamic-grid-within-flexbox.html": "d86995c3fa66013044956145bc60b5a85262065c921222816230e022282664fb",
}


def _paint(style, allowed):
    if style.keys() - allowed - {"background-color"}:
        raise ValueError("unexpected block decoration")
    box = boxes.dimensions(style, root=True)
    if "background-color" in style:
        diagram.put_color(box, "fill", reference.color(style["background-color"]))
    return box


def _program(nodes, css, script, inserted, start):
    first = nodes[0]
    if (len(css) != len(nodes) or first["parent"] != -1 or
            any(n["tag"] != "div" or "image" in n or i and n["parent"] != start + i-1
                for i, n in enumerate(nodes))):
        raise ValueError("expected a chain of blocks")
    styles = [{k: v for k, v in s.items() if k != "selected"} for s in css]
    root = styles[0]
    row = case(first["line"], "reftest", boxes.template(root), "model-retained")
    if inserted:
        split, = re.findall(r"\.splitText\((\d+)\)", script)
        if (len(nodes) != 1 or not first["text"].isascii() or not first["text"].strip() or
                root.get("display") != "grid" or not 0 < int(split) < len(first["text"])):
            raise ValueError("invalid anonymous Grid replacement")
        ctx = _paint(root, {"display", "width", "grid-template-rows", "grid-template-columns"})
        return row | dict(context=ctx | dict(split=int(split)), underlying="split", to=first["text"],
                          children=[_paint(inserted, {"selected"})])
    if any(n["text"].strip() for n in nodes):
        raise ValueError("unexpected block text")
    leaf = _paint(styles[-1], {"width", "height", "display"})
    if root.get("display") == "flex":
        if (len(nodes) != 3 or set(root) != {"display", "width", "height"} or
                set(styles[1]) != {"display", "flex-grow", "min-height"} or
                styles[1]["display"] != "grid" or ".style.alignItems = 'start';" not in script):
            raise ValueError("unexpected flex alignment change")
        child = boxes.dimensions(styles[1]) | dict(flex_grow=float(styles[1]["flex-grow"]))
        return row | dict(declarations=boxes.template(styles[1]), underlying="flex-start",
                          context=boxes.dimensions(root, root=True), children=[child, leaf])
    if root.get("display") != "grid":
        raise ValueError("missing retained Grid")
    if root.get("position") == "relative":
        top, = re.findall(r"\.style.top = '(\d+px)';", script)
        if len(nodes) != 2 or set(root) != {"display", "position", "top", "grid-template-columns"}:
            raise ValueError("unexpected relative Grid")
        return row | dict(context=dict(available_width=784, initial_top=boxes.px(root["top"])),
                          underlying="offset", to="top:" + top, children=[leaf])
    if (len(nodes) < 3 or any(styles[1:-1]) or styles[-1].get("display") != "none" or
            'initiallyHidden.style.display = "block"' not in script or script.count("offsetHeight") != 2):
        raise ValueError("unsupported reveal sequence")
    ctx = _paint(root, {"display", "width", "height"})
    if 'getPropertyValue("grid-template-columns")' not in script:
        padding, = re.findall(r'\.style.paddingBottom = "(\d+px)";', script)
        ctx["next_padding"] = boxes.px(padding)
    return row | dict(context=ctx, underlying="reveal", children=[{} for _ in styles[1:-1]] + [leaf])


def pair(grid, name, ref, browser):
    if sha256((grid / name).read_bytes()).hexdigest() != SOURCES.get(name):
        raise ValueError("unreviewed retained Grid mutation")
    doc = DiagramFixture(grid / name, grid)
    script, = doc.scripts
    if doc.loose_text or doc.stack or doc.special:
        raise ValueError("incomplete retained Grid")
    test = dict(selector="*", css=stylesheet(doc.css), nodes=doc.nodes, images=[], check_wrapper=True)
    target = source(grid / ref, grid)
    inputs = [test, target]
    if ".splitText(" in script:
        color, = re.findall(r"el.style.background = '([a-z]+)'", script)
        node = dict(parent=-1, tag="div", attrs={"style": "background:" + color}, text="", line=1)
        inputs.append(test | dict(nodes=[node], css=""))
    css, rules, *extra = cascade.computed_styles(inputs, browser)
    if any(viewport.origin(styles, diagram=True) is not False for styles in [css, rules, *extra]):
        raise ValueError("unexpected retained Grid viewport")
    header, start = caption(doc.nodes, css)
    match, first = caption(target["nodes"], rules)
    if header != match or not header or target["images"] or len(rules) != first+1:
        raise ValueError("different block reference context")
    row = _program(doc.nodes[start:], css[start:], script, extra[0][0] if extra else None, start)
    rects = reference.rectangles(target["nodes"][first:], rules[first:])
    if not rects:
        raise ValueError("missing block reference paint")
    return row | dict(reference=ref, expected_rectangles=rects)
