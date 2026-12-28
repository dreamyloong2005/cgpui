"""Translate audited WPT DOM generators. Literal tables remain the upstream input."""
from hashlib import sha256
from itertools import product

from grid_wpt_support.layout_phases import Stages
from .geometry_nested import nested, canvas
from .geometry_scroll_sources import scroll_matrix

# Pin only each generator's control flow, not the literal expectations table.
# A program with a new assertion or another mutation must never be truncated.
_ABSOLUTE = "8fe610da22f8863390ee15226290adae8f7f7c641e971ee0cf13e14deb69381c"
_GRID_PARENT = "b6070d7f17adba7237175d7f44ee2fee6d2e79ad608cfdf2df487f30841d0ac1"
_BLOCK_PARENT = "5506f3950b9ddb65d438832898e833ef57386c0ace10b920c1eac31dd2e55e3f"
_GROW = "880545410684b03e99ec0efbfddd6eac8b6ab9ab8f79a1a0c6b0ee7bf275a0c2"


def _append(nodes, line, parent=-1, cls="", style="", **metrics):
    attrs = {k.replace("_", "-"): str(v) for k, v in metrics.items()}
    if cls:
        attrs["class"] = cls
    if style:
        attrs["style"] = style
    nodes.append(dict(tag="div", attrs=attrs, text="", line=line, parent=parent))
    return len(nodes) - 1


def _absolute(nodes, line, data):
    for wm, flow, direction, justify in product(data["writingModes"], data["flexDirections"],
                                                data["directions"], data["justifyContents"]):
        cls = f"{wm} {direction} {flow} justify-content-{justify}"
        _append(nodes, line, cls="title")
        row = (wm.startswith("horizontal") == flow.startswith("row"))
        main, cross = ("width", "height") if row else ("height", "width")
        root = _append(nodes, line, cls="flexbox " + cls, style=f"{main}:80px;{cross}:20px")
        offsets = data["expectations"][wm][flow][direction][justify]
        for item, a, b in (("child1", 40, 10), ("child2", 10, 20)):
            x, y = offsets[item]
            _append(nodes, line, root, style=f"{main}:{a}px;{cross}:{b}px;position:absolute",
                    data_offset_x=x, data_offset_y=y,
                    **{"data-expected-" + main: a, "data-expected-" + cross: b})


def _positions(nodes, line, data, grid):
    variants = product(data["writingModes"], data.get("wraps", [""]), data["flexDirections"],
                       data["directions"], data["justifyContents"], data["alignItems"])
    for variant, x, y in zip(variants, data["x"], data["y"], strict=True):
        wm, wrap, flow, direction, justify, align = variant
        cls = f"{wm} {direction} {flow} justify-content-{justify} align-items-{align} {wrap}"
        _append(nodes, line, cls="title")
        outer = _append(nodes, line, cls="grid" if grid else "relpos")
        root = _append(nodes, line, outer, cls="flexbox " + cls.strip())
        _append(nodes, line, root, cls="abspos", data_offset_x=x, data_offset_y=y)


def _grow(nodes, line, data):
    for g1, g2, w1, w2, target in data["test_cases"]:
        root = _append(nodes, line, cls="min-width-flexbox", data_expected_width=target)
        for g, shrink, basis, width, result in ((g1, 1, 200, 500, w1), (g2, 0, 100, 200, w2)):
            item = _append(nodes, line, root, style=f"flex:{g} {shrink} {basis}px;width:{width}px",
                           data_expected_width=result)
            _append(nodes, line, item)


def _default_sizes(s):
    s.expect("function addExpectedSizes(flexItem){")
    for axis in ("height", "width"):
        attr = f"data-expected-{axis}"
        s.expect(f"if(!flexItem.hasAttribute('{attr}'))flexItem.setAttribute('{attr}',")
        value = int(s.pop())
        s.expect(");")
        for node in s.nodes:
            parent = node["parent"]
            if ("border-box" in node["attrs"].get("class", "").split()
                    or node["tag"] == "div" and parent >= 0 and
                    "flexbox" in s.nodes[parent]["attrs"].get("class", "").split()):
                node["attrs"].setdefault(attr, str(value))
    s.expect("""}
        [].forEach.call(document.querySelectorAll(".flexbox > div"), addExpectedSizes);
        [].forEach.call(document.querySelectorAll(".border-box"), addExpectedSizes);""")
    s.read_check()
    s.take(";")
    if s.pos != len(s.tokens) or not s.done:
        raise ValueError("additional sizing assertions")
    return s.observations[0][0], s.nodes, None


def generated(fixture):
    s = Stages(fixture.scripts, fixture.nodes)
    onload = fixture.document_attrs.get("body", {}).get("onload")
    if matrix := scroll_matrix(s, onload):
        return matrix
    for prefix, translate in (("function addExpectedSizes", _default_sizes),
                              ("for(let outerFlexDirection", nested), ("let canvas", canvas)):
        if s.starts(prefix):
            if onload:
                raise ValueError("additional generator event handler")
            return translate(s)
    if not (s.starts("var expectations") or s.starts("var writingModes") or s.starts("var test_cases")):
        return None
    data = {}
    while s.take("var"):
        name = s.pop()
        s.expect("=")
        if name in data:
            raise ValueError("duplicate matrix variable")
        data[name] = s.value(0)
        s.expect(";")
    fingerprint = sha256(" ".join(s.tokens[s.pos:]).encode()).hexdigest()
    if fingerprint not in (_ABSOLUTE, _GRID_PARENT, _BLOCK_PARENT, _GROW):
        raise ValueError("unverified DOM generator")
    selector = ".min-width-flexbox" if fingerprint == _GROW else ".flexbox"
    if onload != f"checkLayout('{selector}')":
        raise ValueError("unexpected matrix selector")
    line = s.lines[s.pos]
    if fingerprint == _ABSOLUTE:
        _absolute(s.nodes, line, data)
    elif fingerprint in (_GRID_PARENT, _BLOCK_PARENT):
        _positions(s.nodes, line, data, fingerprint == _GRID_PARENT)
    else:
        _grow(s.nodes, line, data)
    return selector, s.nodes, None
