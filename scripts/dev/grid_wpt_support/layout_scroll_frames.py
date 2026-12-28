"""Horizontal Grid model size probes with mandatory CSS scrollbar gutters.

Use asymmetric classic scrollbars so swapped axes cannot pass unnoticed.
No widths or heights are read from a browser. The script's offset-client
differences come from the separate, native calibration element.
"""
from hashlib import sha256
import math
import re

from . import boxes, cascade
from .fixtures import Fixture
from .layout_grid_model import label
from .measurements import Layout, metrics

INTRINSIC = "grid-model/compute-intrinsic-widths-scrollbar-001.html"
FIXED = "grid-model/fixed-width-intrinsic-width-should-exclude-scrollbar-001.html"
MEASURE = "grid-model/grid-container-margin-border-padding-scrollbar-001.html"
DIGESTS = {
    INTRINSIC: "f37f9f4fc8651989444fca9600f8e6ce1a6eba364736e03bb5a9b75afab3cd88",
    FIXED: "b0e70b4c1512ffd27be090ce89d1e0494a4951c050801018c96d31fa8457fc83",
    MEASURE: "aa79c7f7f5dfe832b0289c7bb32ed111d3e5f581e96b4c7ebc83fe70ad3035c3",
}
SCROLL = {"overflow-x": "scroll", "overflow-y": "scroll"}
CLIPPED = {"overflow-x": "hidden", "overflow-y": "hidden"}
CLASSIC = dict(gutter_width=17, gutter_height=13)


def _clip(style):
    if not SCROLL.items() <= style.items():
        raise ValueError("expected two forced scrollbars")
    return style | CLIPPED


def _fixed(nodes, styles):
    # Empty, decorated only by their own internal scrollbars. Keep the
    # preferred CSS widths intact; native layout must reserve both gutters.
    for n, style in zip(nodes[1:], styles[1:], strict=True):
        if (n["parent"] != 0 or n["text"].strip() or
                set(metrics(n)) != {"data-expected-width", "data-expected-height"}
                or style.keys() - {"width", "height", "display", "grid-template-columns", "grid-template-rows",
                                   "grid-column-start", "grid-row-start", "overflow-x", "overflow-y",
                                   "background-color", "selected"}):
            raise ValueError("expected a fixed scrolling item")
    layout = Layout(nodes, [styles[0], *map(_clip, styles[1:])])
    row, = layout.cases()
    if row["kind"] != "geometry" or len(row["children"]) != len(nodes)-1:
        raise ValueError("incomplete fixed scrolling items")
    for child in row["children"]:
        if "width" not in child or "height" not in child:
            raise ValueError("missing fixed size")
        child.update(CLASSIC)
    return [row]


class Intrinsic(Layout):
    def items(self, n, indices):
        node, style = self.nodes[n], self.styles[n]
        if (self.children[n] or set(metrics(node)) != {"data-expected-client-width"}
                or not re.fullmatch(r"repeat\(\d+, \d+px\)", style.get("grid-template-columns", ""))
                or style.get("width") not in ("min-content", "max-content")):
            raise ValueError("expected an anonymous label on fixed columns")
        indices.append(None)
        return [label(node["text"].strip(), style)]


def _intrinsic(nodes, styles):
    if any(s.get("overflow-y") != "scroll" or s.get("overflow-x") != "auto" for s in styles):
        raise ValueError("expected a vertical scrollbar")
    # Only clientWidth is queried. Horizontal overflow cannot resize
    # these fixed columns or remove a forced vertical scrollbar.
    layout = Intrinsic(nodes, [s | CLIPPED for s in styles])
    rows = list(layout.cases())
    if len(rows) != len(nodes) or any(r["kind"] != "geometry" for r in rows):
        raise ValueError("missing intrinsic client measurement")
    for row in rows:
        row.update(property="scroll-frame")
        row["context"].update(read_client_width=True, gutter_width=CLASSIC["gutter_width"], gutter_height=0)
    return rows


def _measure(nodes, styles):
    reference, spacer = nodes[-2:]
    if (reference["attrs"].get("id") != "measure" or reference["parent"] != -1
            or spacer["parent"] != len(nodes)-2 or styles[-2] != SCROLL or set(styles[-1]) != {"min-height"}):
        raise ValueError("missing plain scroll reference")
    height = boxes.px(styles[-1]["min-height"])
    tree, computed = nodes[:-2], styles[:-2]
    dynamic = set()
    for i, node in enumerate(tree):
        if "scroll" not in node["attrs"].get("class", "").split():
            continue
        if node["parent"] != -1 or computed[i].get("width") != "min-content" or metrics(node):
            raise ValueError("unexpected scrolling target")
        computed[i] = _clip(computed[i])
        dynamic.add(node["line"])
        # Only the data-test bases exist before the native probe. Fill
        # the actual generated data-expected-* values in calibrate().
        for key in ("width", "height"):
            base = node["attrs"].get("data-test-" + key + "-without-scrollbar", "")
            if not base.isdecimal():
                raise ValueError("invalid authored scrollbar base")
            node["attrs"]["data-expected-" + key] = base
    rows = list(Layout(tree, computed).cases())
    if not dynamic or any(r["kind"] != "geometry" for r in rows):
        raise ValueError("missing scrolling grid observations")
    for row in rows:
        if row["line"] not in dynamic:
            continue
        dynamic.remove(row["line"])
        row.update(property="scroll-frame")
        row["context"].update(CLASSIC, measure_width=784, measure_min_height=height,
                              **{"measure_" + k: v for k, v in CLASSIC.items()})
        for check in row["checks"]:
            if not check["index"]:
                check["without_scrollbar"] = int(check["authored"])
    if dynamic:
        raise ValueError("missing scrolling target")
    return rows


def calibrate(row, value):
    raw, sep, bounds = value.partition(";")
    if not sep or not raw or not all(v.isdecimal() for v in raw.split()):
        raise ValueError("invalid native frame")
    values = list(map(int, raw.split()))
    if row["context"].get("read_client_width"):
        client, = values
        check, = row["checks"]
        rect = bounds.partition(":")[0].split()
        if len(rect) < 4:
            raise ValueError("missing native grid frame")
        outer = float(rect[2])
        if check["attribute"] != "data-expected-client-width" or not math.isfinite(outer) or client > outer:
            raise ValueError("bad native grid client width")
        check["adjust"] = client - outer
    else:
        width, height, client_width, client_height = values
        if not (0 < client_width <= width and 0 < client_height <= height):
            raise ValueError("bad native calibration sizes")
        bars = dict(width=width-client_width, height=height-client_height)
        generated = set()
        for check in row["checks"]:
            if "without_scrollbar" not in check:
                continue
            key = check["key"]
            if key in generated or key not in bars or check["index"]:
                raise ValueError("unexpected dynamic metric")
            total = check["without_scrollbar"] + bars[key]
            check.update(value=total, authored=str(total))
            generated.add(key)
        if generated != bars.keys():
            raise ValueError("incomplete scrollbar script")
    row["scroll_probe"] = values
    return bounds


def cases(grid, name, browser):
    path = grid / name
    if sha256(path.read_bytes()).hexdigest() != DIGESTS.get(name):
        raise ValueError("unreviewed forced scrollbar document")
    fixture = Fixture(path, grid)
    selector = ".grid"
    if name == MEASURE:
        code, = fixture.scripts
        if re.findall(r"checkLayout\('([^']+)'\)", code) != [selector]:
            raise ValueError("unexpected scrollbar selector")
    else:
        (selector, _), = fixture.stages()
    data = dict(selector=selector, nodes=fixture.nodes, css="\n".join(fixture.css))
    styles, = cascade.computed_styles([data], browser)
    return {INTRINSIC: _intrinsic, FIXED: _fixed, MEASURE: _measure}[name](fixture.nodes, styles)
