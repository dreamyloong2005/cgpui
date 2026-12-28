"""Diagnose the two readings of CSSWG #6057. Neither waives a WPT failure."""
from hashlib import sha256
import re

from . import pixels

PIN = {f"alignment/grid-item-mixed-baseline-00{i}.html": digest for i, digest in enumerate((
    "514a512dcf1013716055da24383395fd2ef7c9998b7d4b7d591160b5b8ad3a3a",
    "7a90e6bd1c5f92d4022285160567956c4c002ff4e8aac7594cd6584cd9562c65",
    "4f4eb988e40e50d2552682c924414c884ee91a9bb96909c5a4b29369fa426305",
), 1)}
FONTS = (30, 15, 10, 20, 20, 20)
BLACK = [0, 0, 0]


def _layout_source(data, reference):
    lines = [line for line in enumerate(data.decode().splitlines(), 1) if line[1].startswith('<div class="grid')]
    [(index, (number, line))] = [(n, pair) for n, pair in enumerate(lines)
                                 if pair[1].startswith('<div class="grid t2 vl">') and 'class="hr lb"' in pair[1]]
    fixed = b".t2 { grid: 100px" in data
    css = "display:grid;grid-template-columns:repeat(3, auto);grid-template-rows:"
    if fixed:
        end = b"place-content: start end" in data or data.index(b"justify-content: end") < data.index(b"justify-content: start")
        css += "100px;" + ("justify-content:end;align-content:start" if end else "justify-content:start;align-content:end")
    else:
        css += "auto"
    css += ";writing-mode:vertical-lr;text-orientation:sideways"
    context = dict(border_top=2, border_bottom=2, border_left=2, border_right=2, stroke_r=0, stroke_g=0, stroke_b=0)
    children = []
    spans = re.findall(r'<span (?:style="([^"]*)" )?class="([^"]+)">[A-Z]<br>[A-Z]</span>', line)
    for i, ((style, classes), em) in enumerate(zip(spans, FONTS, strict=True)):
        names = classes.split()
        first = "fb" in names or "sfb" in names
        content = "lb" in names or "fb" in names
        baseline = "baseline" if first else "last baseline"
        position = "self-start" if first else "self-end"
        align = baseline if reference or not content else position
        decl = "align-self:" + align
        if content or "s" in names:
            decl += ";justify-self:" + ("stretch" if "s" in names else position)
        if "hl" in names or "hr" in names:
            decl += ";writing-mode:horizontal-tb"
        if "hr" in names:
            decl += ";direction:rtl"
        if content and not reference:
            decl += ";align-content:" + baseline
        box = dict(declarations=decl, text_em=em, vertical=i < 2, vertical_rl=False, hard_lines=2,
                   rtl_lines="hr" in names, visibility_hidden=False, ink_r=0, ink_g=0, ink_b=0,
                   stroke_r=0, stroke_g=0, stroke_b=0, fill_r=0, fill_g=255, fill_b=0)
        for side in ("left", "right", "top", "bottom"):
            box["border_"+side] = box["padding_"+side] = 1
        if "pbs" in names:
            box.update(margin_left=5, padding_left=16)
        if style == "padding-block-end:12px" and i == 1:
            box["padding_right"] += 12
        elif style and style != "padding-block-end:0px":
            raise ValueError("unexpected adjustment")
        children.append(box)
    return index, dict(line=number, kind="reftest", declarations=css, property="baseline-grid",
                       context=context, children=children, expected=[])


def _model(fixed, share_orthogonal):
    # Derive both rows, every border and every square Ahem glyph. The
    # first vertical-lr span has 5px margin and 15px start padding.
    big, small, rtl, normal, _, _ = FONTS
    border = 1
    pbs, margin = 15, 5
    shim = (big-small)*4//5
    widths = [2*border+2*big+pbs, 2*border+2*small+shim, 2*border+rtl] + [2*border+normal]*3
    track = 100 if fixed else max(widths[0]+margin, widths[1])
    col = 2*normal+2*border
    heights = [col, small+2*border, 2*rtl+2*border, col, col, col]
    t = 2
    out = []

    def frame(x, y, w, h, s):
        out.extend([[x, y, w, s, *BLACK], [x+w-s, y+s, s, h-2*s, *BLACK],
                    [x, y+h-s, w, s, *BLACK], [x, y+s, s, h-2*s, *BLACK]])

    frame(0, 0, 2*t + track + widths[-1], 2*t + col*3, t)
    # Distance from right border to the last vertical-lr line's
    # alphabetic baseline. An orthogonal synthesized baseline is at
    # the left border; a non-sharing RTL item's self-end is also left.
    distance = border + big*4//5
    for i, (w, h, em) in enumerate(zip(widths, heights, FONTS)):
        x, y = t, t+(i % 3)*col
        if i < 2:
            x += track-w
        if i == 2 and share_orthogonal:
            x += track-distance
        if i >= 3:
            x += track
        if i in (1, 2):
            y += col-h
        out.append([x, y, w, h, 0, 255, 0])
        frame(x, y, w, h, border)
        for j in range(2):
            left = (pbs if i == 0 else 0) + (j*em if i < 2 else 0)
            top = j*em if i >= 2 else 0
            out.append([x+border+left, y+border+top, em, em, *BLACK])
    return out


def _panel(name, a, b):
    if sha256(a+b"\0"+b).hexdigest() != PIN[name]:
        return
    index, row = _layout_source(a, False)
    other, target = _layout_source(b, True)
    if index != other or row["declarations"] != target["declarations"]:
        return
    fixed = "100px" in row["declarations"]
    actual, expected = _model(fixed, False), _model(fixed, True)
    return row | dict(file=name, reference=name.replace(".html", "-ref.html"), baseline_index=index,
                      reference_case=target, actual=actual, expected_rectangles=expected,
                      **pixels.compare(actual, expected))


def diagnose(grid, checks):
    """Match both traces exactly. For investigation only, not acceptance."""
    results = {}
    for c in checks:
        name = c.get("file")
        if c.get("status") != "failed" or name not in PIN or type(c.get("id")) is not int:
            continue
        try:
            reference = name.replace(".html", "-ref.html")
            panel = _panel(name, (grid/name).read_bytes(), (grid/reference).read_bytes())
        except (OSError, ValueError):
            continue
        if panel and panel | dict(id=c["id"]) == c:
            results[c["id"]] = dict(
                rule="orthogonal-baseline-preference", unresolved=True,
                issue="https://github.com/w3c/csswg-drafts/issues/6057",
                spec="https://www.w3.org/TR/css-align-3/#baseline-terms",
                reference_line=c["reference_case"]["line"], reference_file=reference,
                rtl_self_end_x=panel["actual"][18][0], shared_last_baseline_x=panel["expected_rectangles"][18][0])
    return results
