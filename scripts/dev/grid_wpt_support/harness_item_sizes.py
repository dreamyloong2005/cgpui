"""Translate live grid-template-* reads following literal item class changes."""
import re

from .box_lengths import linear_size, px
from .boxes import declarations
from .definition_sources import Statements
from .harness_boxes import grid_style
from .harness_sources import Source
from .parsing_cases import TRACKS, case
from .parsing_literals import unquote

_HELPER = """
"use strict";
const cs = getComputedStyle(document.getElementById("grid"));
const item = document.getElementById("item");
function check(name, size) {
  item.className = name;
  test(function() {
    assert_equals(cs.gridTemplateColumns, size + "px", "grid-template-columns");
  }, name + " - columns");
  test(function() {
    assert_equals(cs.gridTemplateRows, size + "px", "grid-template-rows");
  }, name + " - rows");
}
"""
_SIZES = {prefix + axis for prefix in ("min-", "max-", "") for axis in ("width", "height")}


def _class_style(doc, classes):
    if not re.fullmatch(r"[\w-]+(?: [\w-]+)*", classes):
        raise ValueError("expected simple class names")
    keys = {"." + name for name in classes.split()} | {"#item"}
    style = {}
    for selector, rule in doc.rules:
        if selector in keys:
            style.update(rule)
    style.pop("background", None)
    if (style.keys() - _SIZES or any(not linear_size(v) and not re.fullmatch(r"\d+(px|%)", v)
                                     for v in style.values())):
        raise ValueError("unsupported grid item declaration")
    return declarations(style, _SIZES) or ";"  # an empty class still resets the previous phase


def _fixed(style):
    result = {axis: px(style[axis]) for axis in ("width", "height")}
    if min(result.values()) <= 0:
        raise ValueError("expected nonzero fixed block dimensions")
    return result


def extract(path, *, lane=None):
    doc = Source(path)
    name = "grid-lanes" if lane else "grid"
    prop = f"grid-template-{lane}s" if lane else "grid"
    grid, item, content = (doc.ids[key] for key in (name, "item", "content"))
    if (doc.nodes[grid]["parent"] != -1 or doc.children[grid] != [item] or
            doc.children[item] != [content] or doc.children[content] or
            any(node["tag"] != "div" or node["attrs"].keys() != {"id"} for node in doc.nodes) or
            doc.ids.keys() - {"log", name, "item", "content"}):
        raise ValueError("expected one grid item containing one fixed block")
    root = doc.style(grid, {"display", prop, "width", "height"})
    if root.get("display") != name or (lane and prop not in root):
        raise ValueError("expected Grid display")
    context = _fixed(root)
    block = _fixed(doc.style(content, {"width", "height"}))
    # An empty fixed block is an unbreakable intrinsic contribution. Its
    # dimensions are not preferred sizes on the item itself.
    child = dict(min_content=block["width"], max_content=block["width"],
                 line_height=block["height"])
    script = Statements(doc.code, doc.line)
    if lane:
        script.expect(f'''"use strict";
            const cs = getComputedStyle(document.getElementById("grid-lanes"));
            const item = document.getElementById("item");
            function check(name, size) {{
              item.className = name;
              test(function() {{
                assert_equals(cs.gridTemplate{lane.title()}s, size + "px", "{prop}");
              }}, name + " - {lane}s");
            }}''')
    else:
        script.expect(_HELPER)
    phases = []
    while script.take("check"):
        line = script.lines[script.pos - 1]
        script.expect("(")
        classes = unquote(script.pop())
        script.expect(",")
        size = script.pop()
        if not re.fullmatch(r"0|[1-9]\d*", size):
            raise ValueError("expected an integer pixel result")
        script.expect(");")
        phases.append(_class_style(doc, classes))
        if lane:
            yield case(line, "resolved", grid_style(root), prop, size + "px", context=context,
                       children=[dict(child, declarations=phases[-1])], layout_phase=len(phases),
                       layout_replay="inert-snapshot")
            continue
        for key in TRACKS:
            yield case(line, "relayout", grid_style(root), key, size + "px", context=context,
                       children=[child], phases=len(phases), to="\x1e".join(phases))
    if script.pos != len(script.tokens):
        raise ValueError("unexpected statements following class changes")
