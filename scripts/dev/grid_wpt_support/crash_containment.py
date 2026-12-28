"""Reviewed WPT Grid mutations involving anonymous items and subgrids.

The universal selector in two triggers applies to *every* element, even
style and script. Keep their actual source as visible anonymous text.
"""
from hashlib import sha256
import re

from . import boxes
from .parsing_cases import case
from .parsing_fixtures import Fixture

STATIC = "subgrid/crashtests/contain-strict-subgrid.html"
APPEND = "subgrid/crashtests/contain-strict-nested-subgrid.html"
REFLOW = "subgrid/crashtests/subgrid-reflow-root.html"
PAINT = "subgrid/subgrid-paint-containment-change-crash.html"
EMBED = "grid-definition/grid-add-positioned-block-item-after-inline-item-crash.html"
DIGESTS = {
    STATIC: "e5a4fbc069937eccb0de54e938307b92ba3a2ab2e0721910b651331d072d3c9f",
    APPEND: "64ef7c881f9cf34c9fdcf7ced0470e8a857ebfd36dcb45c68a4260e869118059",
    REFLOW: "c53eab40c4287e2b19dc78b9df619be0060f3eed87951e8ace9c96e9464e7f0a",
    PAINT: "cce9958d0e73de10306727d20c2187ad7249da4ee0f87cdd374906898314e422",
    EMBED: "27b39798c8471a2c4d45bc22e98f89899b23ccdb5b9ae652d60b0e710c923054",
}


def _text(value):
    return dict(direct_text=True, declarations=value)


def _css(style):
    return boxes.declarations(style, boxes.GRID | {"contain", "grid"})


def _universal(doc, source, name):
    # The only non-whitespace character runs are raw-text HTML elements
    # inside the implicit head. The empty body still has its UA margins.
    rule = doc.rules["*"].copy()
    rule["display"] = "grid"  # blockified root and in-flow Grid items
    scroll = rule.pop("overflow", "") == "scroll"
    frame = dict(gutter_width=17, gutter_height=13, scrollable_x=True, scrollable_y=True) if scroll else {}

    def element(*items, **extra):
        return dict(frame, template=_css(rule), children=list(items), **extra)

    links = [element() for _ in re.finditer(r"<link ", source)]
    raw = [element(_text(m[2])) for m in re.finditer(r"<(style|script)>(.*?)</\1>", source, re.S)]
    elements = [element(*links, *raw), element(margin_top=8, margin_left=8, margin_right=8, margin_bottom=8)]
    return case(1, "crash", _css(rule | doc.rules.get("html", {})), "content-crash", "no crash",
                context=dict(frame, available_width=800), children=elements + [element()],
                underlying="append-head" if name == REFLOW else "append-root",
                adaptation="blockified html/head/body, visible head children and raw text; native append")


def request(path, name):
    if sha256(path.read_bytes()).hexdigest() != DIGESTS[name]:
        raise ValueError("unreviewed anonymous item crash document")
    source = path.read_text(encoding="utf-8")
    doc = Fixture(path)
    if name in (APPEND, REFLOW):
        return _universal(doc, source, name)
    root, = doc.stack[0].children
    css = _css(doc.style(root))
    update = ""
    if name == STATIC:
        item, = root.children
        children = [dict(template=_css(doc.style(item)), children=[_text(item.text)])]
        action = "strict"
    elif name == PAINT:
        # These two custom elements are blockified items. The outer
        # one is itself a subgrid; the inner one changes its border.
        one, = doc.ids["change"].children
        foo = re.search(r'<foo style="([^"]+)">\s*<bar id="x">([^<]+)</bar>', source)
        nested = dict(template=foo[1], children=[dict(block_text=True, declarations=foo[2])])
        children = [dict(template=_css(doc.target("change")), children=[
            dict(block_text=True, declarations=one.text), nested])]
        action = "paint"
        update = "contain:" + re.search(r"\.style.contain = '(\w+)'", source)[1]
    else:
        children = [_text(root.text), dict(boxes.dimensions(doc.rules["embed"]), viewport_cb=True)]
        action = "append-embed"
    return case(1, "crash", css, "content-crash", "no crash", context=dict(available_width=784),
                children=children, underlying=action, to=update, adaptation="retained Grid: " + action)
