"""Grid §10.2: verify both competing edges for abspos static baseline fallback."""
from collections import Counter
from hashlib import sha256
from itertools import product

from . import pixels
from .static_overflow_proof import exact

PREFIX = "abspos/grid-abspos-staticpos-"
# Hash both the test and its block-layout reference, separated by NUL.
PIN = {
    "align-self-vertWM-002": "0aab118a59ec8a2c1d1fe5c0177be6f64dc262ac1690eeb8fe6c03bbc74b083c",
    "align-self-vertWM-004": "1e4bbeffe60d0b57bb85bcf163c25463aa669c563269ecc18e5585118fb4b562",
    "align-self-vertWM-last-baseline-002": "b397806205fb9cc649b7ff8a17dd89ea43f2046aef8bfe7d8b6f5fd5c2215cc9",
    "align-self-vertWM-last-baseline-004": "5b96e1e6895dcae3125b63e565319b983f03cfcf772ec3d92c5ff03f5ca6b75e",
    "justify-self-rtl-002": "95847e2de9bcb50a6d58f19b7bfb6429217fdcf26641d1f6317d15177da46e6e",
    "justify-self-rtl-004": "39df09a1d1f463cfc3afdd9b414e055ff3540ac0dd1cdd3837b6bc54c01f0fb2",
    "justify-self-rtl-last-baseline-002": "9d888ddfce47858a0a50ee04926c60dc512a7cbdb4409702d24272bb81aa7a41",
    "justify-self-rtl-last-baseline-004": "5e6141362f9731ee3f3cbac86bb9569247edf332b11aa17f26e7f77c000b0afd",
}


def _pinned(grid, names):
    for key, digest in PIN.items():
        name = PREFIX + key + ".html"
        if name not in names:
            continue
        try:
            source = (grid/name).read_bytes()
            ref = (grid/(PREFIX + key + "-ref.html")).read_bytes()
        except OSError:
            continue
        if sha256(source + b"\0" + ref).hexdigest() == digest:
            yield name


def _paint(w, h, x, y):
    # Reconstruct every layer, including the uncut overflow in small tiles.
    w, h = w+4, h+6
    return [[64, 64, w, h, 255, 255, 0], [64, 64, w, 1, 0, 0, 0],
            [64+w-1, 65, 1, h-2, 0, 0, 0], [64, 64+h-1, w, 1, 0, 0, 0],
            [64, 65, 1, h-2, 0, 0, 0], [x, y, 6, 8, 0, 128, 128]]


def panels(vertical, external, small, last):
    """The baseline panel and its two original, independently run WPT controls."""
    w, h = (2, 4) if small else (30, 22)
    outer, main, cross = (0, 2, 2) if small else (2, 20, 14)
    x, y = f"{outer}px {main}px {outer}px", f"3px {cross}px 3px"
    if vertical:
        family, prop = "align-self-vertWM", "align-self"
        columns, rows, parent, child = y, x, "writing-mode:vertical-rl", "writing-mode:horizontal-tb"
    else:
        family, prop = "justify-self-rtl", "justify-self"
        columns, rows, parent, child = x, y, "direction:rtl", "direction:ltr"
    context = dict(width=w, height=h, padding_left=1, padding_right=1, padding_top=2, padding_bottom=2,
                   shift_x=64, shift_y=64, border_left=1, border_right=1, border_top=1, border_bottom=1,
                   stroke_r=0, stroke_g=0, stroke_b=0, fill_r=255, fill_g=255, fill_b=0)
    item = dict(absolute=True, width=6, height=8, fill_r=0, fill_g=128, fill_b=128)
    # Content starts at (66,67). Only a positioned Grid establishes the CB
    # and resolves lines 2/3. The physical x tracks run from right to left.
    if external:
        rect = [66, 67, w, h]
    else:
        context["stack_level_zero"] = True
        rect = [66+w-outer-main, 67+3, main, cross]
    left, top, width, _ = rect
    # First/last baseline use the subject's physical left/right respectively.
    # Whether safety can change that result is checked separately below.
    right = left + width - item["width"]
    subject, container = (right, left) if last else (left, right)

    # The paired block reference uses authored margins, not grid tracks.
    start, end = (-4, 0) if small else ((24, 0) if external else (22, 8))
    css = f"display:grid;grid-template-columns:{columns};grid-template-rows:{rows};{parent}"
    area = "grid-column-start:2;grid-column-end:3;grid-row-start:2;grid-row-end:3;"

    def panel(value, actual_x, margin):
        tail = "-004" if external else "-002"
        if value == "last baseline":
            tail = "-last-baseline" + tail
            line, tile = 53-external+3*small, int(small)
        else:
            # (source line offset relative to baseline, tile in size group)
            delta, offset = {"baseline": (0, 3), "start": (4, 5), "end": (5, 6),
                             "self-start": (6, 7), "self-end": (7, 8)}[value]
            line, tile = 59-external+25*small+delta, 13*small+offset
        stem = PREFIX + family + tail
        box = dict(item, declarations=f"{area}{prop}:{value};{child}")
        if external:
            # Four cleared big rows before the small ones. Last-baseline
            # documents have no clear, so both floats are on the first row.
            stride, rise = (16, 15) if small else (39, 33)
            if value == "last baseline":
                x, y = 39*small, 0
            elif value == "baseline":
                x, y = 0, 132*small + rise
            else:
                x, y = (offset-4)*stride, 132*small + 2*rise
            box.update(cb_x=-8-x, cb_y=-8-y, cb_width=800, cb_height=600)
        actual = _paint(w, h, actual_x, top)
        expected = _paint(w, h, 66+margin, 67 if external else 70)
        return dict(kind="reftest", file=stem+".html", reference=stem+"-ref.html", line=line,
                    float_tile=tile, declarations=css, property="", expected=[], context=context,
                    children=[box],
                    comparison_scale=1, actual=actual, expected_rectangles=expected,
                    **pixels.compare(actual, expected))

    base = panel("last baseline" if last else "baseline", subject, end if last else start)
    fallback = panel("self-end" if last else "self-start", subject, start if last else end)
    opposite = panel("end" if last else "start", container, end if last else start)
    return (base, fallback, opposite), rect


def _fits_viewport(panel):
    child, = panel["children"]
    left, top = 64+child["cb_x"], 64+child["cb_y"]
    return all(left <= a and a+w <= left+800 and top <= b and b+h <= top+600
               for a, b, w, h, *_ in (panel["actual"][-1], panel["expected_rectangles"][-1]))


def verify(grid, checks):
    if any(type(c.get("id")) is not int or type(c.get("file")) is not str for c in checks):
        return {}
    ids = Counter(c.get("id") for c in checks)
    pinned = set(_pinned(grid, {c.get("file") for c in checks}))
    candidates = [c for c in checks if c.get("file") in pinned]
    if any(type(c.get(k)) is not int for c in candidates for k in ("line", "float_tile", "comparison_scale")):
        return {}
    lines = {(c["file"], c.get("line")): c for c in candidates}
    tiles = Counter((c["file"], c.get("float_tile")) for c in candidates)
    if len(lines) != len(candidates):
        return {}

    def match(model):
        c = lines.get((model["file"], model["line"]))
        if not c or tiles[model["file"], model["float_tile"]] != 1:
            return None
        index = c.get("id")
        if ids[index] == 1 and exact(c, dict(model, id=index)):
            return dict(id=index, file=c["file"], line=c["line"])

    result = {}
    for vertical, external, small, last in product((False, True), repeat=4):
        # For a positioned small Grid, the 6px child cannot fit even
        # within the original 4px padding box. Do not infer safe alignment
        # from a plain self-* control there (Align §4.4.1.2).
        if small and not external:
            continue
        models, rect = panels(vertical, external, small, last)
        base, fallback, opposite = (match(model) for model in models)
        if not (base and fallback and opposite):
            continue
        test, self_control, grid_control = models
        if (test["status"] != "failed" or self_control["status"] != "passed"
                or grid_control["status"] != "passed" or test["actual"] != self_control["actual"]
                or test["expected_rectangles"] != grid_control["actual"]):
            continue
        # For external small, the 6px subject covers the 2px static
        # rectangle and still fits entirely inside the viewport.
        x, y, w, h = test["actual"][-1][:4]
        if external and not all(map(_fits_viewport, models)):
            continue
        if small and not (x <= rect[0] and rect[0]+rect[2] <= x+w and y <= rect[1] and rect[1]+rect[3] <= y+h):
            continue
        axis = "align" if vertical else "justify"
        result[base["id"]] = dict(
            rule="static-baseline-self-edge", spec="https://www.w3.org/TR/css-align-3/#baseline-values",
            grid_spec="https://www.w3.org/TR/css-grid-2/#static-position",
            grid_placement="https://www.w3.org/TR/css-grid-2/#abspos-items",
            static_position="https://www.w3.org/TR/css-position-3/#staticpos-rect",
            alignment=f"https://www.w3.org/TR/css-align-3/#{axis}-abspos",
            overflow="https://www.w3.org/TR/css-align-3/#auto-safety-position",
            axis="block" if vertical else "inline", static_rect=rect,
            containing_block="viewport" if external else "grid", fallback="safe self-end" if last else "safe self-start",
            subject_x=x, container_x=test["expected_rectangles"][-1][0],
            subject_control=fallback, container_control=opposite)
    return result
