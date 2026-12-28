"""Two opposite first-baseline groups versus manually offset floats.

All derivations use integer tenths of a CSS pixel, which include all the
authored lengths and Ahem fifths exactly. Replay both the passing and
failing panels, then scale the actual native inputs to test exact vertices.
"""
from hashlib import sha256
import re

from . import baseline_diagrams, pixels, protocol, reftest_paint, sampling

# Combined test, reference and all three linked stylesheets, in this order.
PINS = {
    "horiz": "288f807c6e51602c0ffcc34718738d2a952c31b8032cab4072e91d01eb94da17",
    "vertical-lr": "67313f77f6fa1b40d57255381ff3f4b0e4566864bb5dede8e7af5cc068483a21",
    "vertical-rl": "f4cc27ed9eacea74641ba8300c89bf6b9a4bb80a96dcfa17df08aa443803e662",
}


def filename(mode):
    return f"alignment/self-baseline/grid-self-baseline-{mode}-007.html"


def _source(grid, mode):
    name = filename(mode)
    paths = [name, name.replace(".html", "-ref.html"), "../support/alignment.css",
             "../support/grid.css", "../../fonts/ahem.css"]
    raw = [(grid / p).read_bytes() for p in paths]
    if sha256(b"\0".join(raw)).hexdigest() != PINS[mode]:
        raise ValueError("unreviewed baseline source")
    lines = [n for n, line in enumerate(raw[0].decode().splitlines(), 1) if '<div class="block grid ' in line]
    ref = raw[1].decode()
    edge = "right" if mode == "vertical-rl" else "left"
    match, = re.finditer(r'style="margin-' + edge + r': *(\d+)(?:\.(\d))?px;"', ref)
    return lines, 10 * int(match[1]) + int(match[2] or 0), ref.count("\n", 0, match.start()) + 1


def _input(mode, tile):
    # Independently reconstruct the reviewed cascade. The protocol's
    # padding fields include the corresponding border widths.
    horiz = mode == "horiz"
    css = "display:grid" + ("" if horiz else ";grid-auto-flow:column")
    css += ";justify-content:start;align-content:start;justify-items:baseline;align-items:baseline"
    css += ("" if horiz else ";writing-mode:" + mode) + ";text-orientation:sideways"
    frame = dict(width=200, shift_x=32, shift_y=32, fill_r=128, fill_g=128, fill_b=128)
    if horiz:
        frame["height"] = 300
    children = []
    for i, em in enumerate((24, 32, 48, 64)):
        rl = (mode == "vertical-rl") != (i >= 2)
        wm = "vertical-rl" if rl else "vertical-lr"
        child = dict(declarations="" if wm == mode else ";writing-mode:" + wm,
                     margin_left=12, margin_right=6, margin_top=10, margin_bottom=4,
                     padding_left=34 if tile and i == int(horiz) else 12,
                     padding_right=35 if tile and i == int(not horiz) else 8, padding_top=8, padding_bottom=10,
                     border_top=2, border_right=5, border_bottom=3, border_left=4,
                     min_content=em, max_content=em, space_width=em, line_height=em, word_0=em,
                     vertical=True, vertical_rl=rl, sideways=True, ahem_accent=True,
                     stroke_r=0, stroke_g=0, stroke_b=0, glyph_r=0, glyph_g=0, glyph_b=0)
        children.append(child)
    return dict(kind="reftest", expected=[], property="", declarations=css, context=frame,
                children=children, baseline_tile=tile, float_margin_x=10)


def _rectangles(row, mode, margin):
    # Ahem É's alphabetic baseline lies 1/5 em from line-under (left).
    # Maximize the two outer extents independently within each group.
    left, right = [], []
    for item in row["children"]:
        em = item["line_height"]
        left.append(10 * (12 + item["padding_left"]) + 2 * em)
        right.append(10 * (6 + item["padding_right"]) + 8 * em)
    under = [max(left[:2]), max(left[2:])]
    widths = [under[0] + max(right[:2]), under[1] + max(right[2:])]
    track = max(widths)
    y, ink = 320, []
    for i, item in enumerate(row["children"]):
        group = i // 2
        if margin is None:
            # Grid: start-align the track; inside it each group falls
            # back to its own physical self-start, without losing alignment.
            origin = 2320 - track if mode == "vertical-rl" else 320
            if item["vertical_rl"]:
                origin += track - widths[group]
        else:
            # Independent inline-block lines: the two floats use their
            # parent's block-start edge, not each item's self-start.
            inset = margin if group else 0
            origin = 2320 - widths[group] - inset if mode == "vertical-rl" else 320 + inset
        baseline = origin + under[group]
        em = item["line_height"]
        x, top = baseline - left[i] + 120, y + 100
        w, h = left[i] + right[i] - 180, em * 10 + 180
        ink.extend([[x, top, w, 20], [x+w-50, top+20, 50, h-50],
                    [x, top+h-30, w, 30], [x, top+20, 40, h-50],
                    [baseline, top+80, 8*em, 10*em]])
        y += h + 140
    frame = [320, 320, 2000, 3000 if mode == "horiz" else y-320, 128, 128, 128]
    return [frame] + [[*box, 0, 0, 0] for box in ink], widths


def _scale(row):
    def box(fields):
        return {key: 10 * v if type(v) in (int, float) and not key.startswith(("fill_", "stroke_", "glyph_"))
                else v for key, v in fields.items()}
    return row | dict(context=box(row["context"]), children=[box(item) for item in row["children"]])


def _coverage(commands):
    return sampling.sample([[10*x, 10*y, 10*w, 10*h, *rgb] for x, y, w, h, *rgb in commands])


def _verify_pair(records, mode, source, answers):
    lines, margin, ref_line = source
    if len(lines) != 2 or any(status != "ok" for status, value in answers):
        return
    for i, record in enumerate(records):
        row = _input(mode, i)
        name = filename(mode)
        ref = name.replace(".html", "-ref.html")
        row.update(file=name, id=record["id"], line=lines[i], reference=ref,
                   expected_rectangles=record["expected_rectangles"])
        actual = reftest_paint.paint(answers[2*i][1])
        if record != row | baseline_diagrams.compare(row, actual):
            return
        native, widths = _rectangles(row, mode, None)
        control, _ = _rectangles(row, mode, margin if i else 0)
        difference = pixels.compare(native, control, 8000, 6000)
        if (reftest_paint.paint(answers[2*i+1][1]) != native
                or _coverage(actual) != native or _coverage(row["expected_rectangles"]) != control
                or any(record[k] != v for k, v in difference.items())):
            return
    inset = widths[0] - widths[1]
    if inset > 0 and inset != margin:
        return dict(rule="float-baseline-margin", spec="https://www.w3.org/TR/css-grid-2/#algo-baseline-shims",
                    reference=ref, reference_line=ref_line, group_widths_px=[w/10 for w in widths],
                    grid_inset_px=inset/10, reference_inset_px=margin/10, exact_vertex_scale=10,
                    control_id=records[0]["id"])


def verify(grid, checks):
    """Classify only when all four complete streams per source match the derivation."""
    plans, requests = [], []
    for mode in PINS:
        pair = [c for c in checks if c.get("file") == filename(mode)]
        if ([c.get("status") for c in pair] != ["passed", "failed"]
                or [c.get("baseline_tile") for c in pair] != [0, 1]):
            continue
        try:
            source = _source(grid, mode)
        except (OSError, ValueError):
            continue
        plans.append((pair, mode, source, len(requests)))
        for i in range(2):
            row = _input(mode, i)
            requests.extend((row, _scale(row)))
    results = {}
    answers = protocol.run(requests) if requests else []
    if len(answers) != len(requests):
        return {}
    for pair, mode, source, start in plans:
        try:
            proof = _verify_pair(pair, mode, source, answers[start:start+4])
            if proof:
                results[pair[1]["id"]] = proof
        except (IndexError, KeyError, OverflowError, TypeError, ValueError):
            continue
    return results
