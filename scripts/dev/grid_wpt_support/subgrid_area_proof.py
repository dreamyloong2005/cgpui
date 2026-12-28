"""Grid §§5.3, 9 and 10.1: independently audit ten positioned counter panels.

The ordinary reference's 27 + 7*30 grid is wider than its padding box.
Only auto end lines can depend on that overflow. A new control removes
the overhang at the unused last track, never changing the original match.
"""
from copy import deepcopy
from hashlib import sha256

from . import counter_frames, protocol

TEST = "subgrid/abs-pos-002.html"
REF = "subgrid/abs-pos-002-ref.html"
PIN = "6d8fa418e906d174d746fac81f0c55e3130d9845346bd8b63f5c51602a1fbde2"
TRACK = 30
BORDER = 3
SPAN = 8 * TRACK
PADDING_BOX = SPAN - 2*BORDER
REF_GRID = TRACK - BORDER + 7*TRACK
OVERHANG = REF_GRID - PADDING_BOX
HOST_X = 1 + 2 + TRACK
HEIGHT = 12 + 4 + 1
ADVANCE = 2*(1+1) + 12 + 2*BORDER + HEIGHT
POSITIONS = ((3, 5), (3, -1), (3, 0), (0, 3), (0, 1))


def _placement(i, ref):
    a, b = POSITIONS[i % len(POSITIONS)]
    # The reference uses an auto end and a physical inset instead of
    # the explicit -1 in the second LTR panel. The RTL panel keeps -1.
    if ref and i == 1:
        b = 0
    offset = {1: 33, 4: -10, 6: 13, 9: -33}.get(i, 0) if ref else 0
    return a, b, offset


def _label(word, declarations, rgb, italic, rtl):
    r, g, b = rgb
    return dict(declarations=declarations, paint_label=True, text_em=12, monospace=True,
                line_height=12, fill_r=r, fill_g=g, fill_b=b, ink_r=0, ink_g=0, ink_b=0,
                italic=italic, rtl_word=rtl, **{f"text_char_{j}": ord(c) for j, c in enumerate(word)})


def _frame(i, ref):
    rtl = i >= 5
    direction = ";direction:rtl" if rtl else ""
    a, b, inset = _placement(i, ref)
    position = ";".join(f"grid-column-{side}:{n}" for side, n in (("start", a), ("end", b)) if n)
    x = dict(_label("x", position, [192]*3, False, rtl), absolute=True, left=inset if rtl else 0,
             right=0 if rtl else inset, top=0, bottom=0)
    border = dict(border_top=3, border_left=3, border_bottom=3, border_right=3,
                  stroke_r=0, stroke_g=0, stroke_b=0)
    placement = "grid-column-start:2;grid-column-end:span 8;grid-row-start:2;grid-row-end:span 2"
    columns = "27px repeat(7, 30px)" if ref else "subgrid"
    sub = dict(border, declarations=placement+direction, children=[x], static_grid_item=False,
               template=f"display:grid;grid-template-columns:{columns};grid-template-rows:auto"+direction,
               min_height=23, stack_level_zero=True, padding_top=4, padding_bottom=1,
               padding_left=0 if ref else 10, padding_right=0 if ref else 33, fill_r=255, fill_g=255, fill_b=0)
    if not ref:
        sub["min_width"] = 49
    numbers = [_label(str(n), "grid-row-start:1", [255, 192, 203], True, False) for n in range(1, 11)]
    template = "display:grid;grid-template-columns:repeat(10, 30px)"
    template += (" 100px" if ref else "") + ";grid-template-rows:repeat(4, auto)"
    if not ref:
        template += ';grid-template-areas:". . . . . . . . . . .";grid-auto-columns:100px;grid-auto-rows:100px'
    return dict(border, border_top=1, border_bottom=1, border_left=1, border_right=1,
                width=500, padding_left=2, padding_right=2, padding_top=1, padding_bottom=1,
                template=template+";justify-content:start;align-content:start", children=numbers+[sub])


def _sheet(ref):
    return dict(line=54 if ref else 60, kind="reftest", property="counter-frames", declarations="",
                expected=[], context={"em": 12}, children=[_frame(i, ref) for i in range(10)])


def _silver(i, ref):
    # Measure inward from the host's border-box start. The subgrid lines
    # align to the parent, but its edge lines exclude borders and padding.
    rtl = i >= 5
    start_padding, end_padding = (33, 10) if rtl else (10, 33)
    a, b, inset = _placement(i, ref)
    first = BORDER + (0 if ref else start_padding)
    last = BORDER + REF_GRID if ref else SPAN - BORDER - end_padding
    auto_end = BORDER + (max(PADDING_BOX, REF_GRID) if ref else PADDING_BOX)
    start = (a-1)*TRACK if a else BORDER
    end = {0: auto_end, -1: last, 1: first, 3: 2*TRACK, 5: 4*TRACK}[b] - inset
    x = HOST_X + (SPAN - end if rtl else start)
    return [x, i*ADVANCE + 2+12+BORDER, end-start, HEIGHT, 192, 192, 192]


def _trace(data, ref):
    # Check every solid rectangle independently. Glyph positions, mask
    # bytes and colors must match in full between all three native runs.
    fields = iter(data.split())
    masks = []

    def solid(*expected):
        for x in expected:
            if float(next(fields)) != x:
                return False
        return True

    def frame(x, y, w, h, b):
        return (solid(x, y, w, b, 0, 0, 0) and solid(x+w-b, y+b, b, h-2*b, 0, 0, 0)
                and solid(x, y+h-b, w, b, 0, 0, 0) and solid(x, y+b, b, h-2*b, 0, 0, 0))

    def word(s):
        if next(fields) != "G" or bytes.fromhex(next(fields)) != s or int(next(fields)) != len(s):
            return False
        masks.append([next(fields) for _ in range(8*len(s))])
        return True

    for i in range(10):
        y = ADVANCE*i
        if not frame(0, y, 506, ADVANCE, 1):
            return
        for n in range(10):
            if not solid(3+n*TRACK, y+2, TRACK, 12, 255, 192, 203) or not word(str(n+1).encode()):
                return
        if (not solid(HOST_X, y+14, SPAN, 23, 255, 255, 0)
                or not frame(HOST_X, y+14, SPAN, 23, BORDER)
                or not solid(*_silver(i, ref)) or not word(b"x")):
            return
    if next(fields, None) is None:
        return masks


def _verify(c, row):
    delta = [i for i in range(10) if _silver(i, False) != _silver(i, True)]
    control = deepcopy(row["reference_case"])
    for i in delta:
        # Shrink only an unused terminal track. Real lines 3 and 5,
        # the grid area, border box and all authored insets stay put.
        box = control["children"][i]["children"][-1]
        box["template"] = box["template"].replace("repeat(7, 30px)", "repeat(6, 30px) 27px")
    values = protocol.run([row, row["reference_case"], control])
    if len(values) != 3 or any(status != "ok" for status, _ in values):
        return
    left, right, check = values
    if (left != check or c != row | counter_frames.compare(row, left[1], [right])
            or c.get("differing_pixels") != len(delta)*HEIGHT*OVERHANG):
        return
    sizes, _, actual = counter_frames._read(row, left[1])
    reference, _, expected = counter_frames._read(row["reference_case"], right[1])
    if sizes != [506, ADVANCE]*10 or reference != sizes:
        return
    glyphs = _trace(actual, False)
    if not glyphs or glyphs != _trace(expected, True):
        return
    return dict(rule="subgrid-abspos-reference-overflow", spec="https://www.w3.org/TR/css-grid-2/#abspos-items",
                padding_box=PADDING_BOX, reference_tracks=REF_GRID, overhang=OVERHANG,
                panels=delta, actual_rects=[_silver(i, False)[:4] for i in delta],
                reference_rects=[_silver(i, True)[:4] for i in delta], identical_control=True)


def verify(grid, checks):
    result = {}
    for c in checks:
        if c.get("file") != TEST or c.get("status") != "failed" or type(c.get("id")) is not int:
            continue
        row = dict(_sheet(False), id=c["id"], file=TEST, reference=REF, reference_case=_sheet(True))
        if any(c.get(k) != v for k, v in row.items()) or c.get("native_error"):
            continue
        # Replay the exact original wire inputs (including integer/float
        # spellings), without feeding outcome fields back to the adapter.
        row = {k: c[k] for k in row}
        try:
            if sha256((grid/TEST).read_bytes() + b"\0" + (grid/REF).read_bytes()).hexdigest() != PIN:
                continue
            if evidence := _verify(c, row):
                result[c["id"]] = evidence
        except (OSError, ValueError, IndexError, StopIteration):
            continue
    return result
