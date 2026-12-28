"""Horizontal Grid's default dominant baseline against central-baseline masks."""
from hashlib import sha256
from math import ceil
from typing import NamedTuple

from . import dominant_baseline_labels as labels
from .sampling import _float32

SPEC = "https://www.w3.org/TR/2024/WD-css-inline-3-20241218/#dominant-baseline-property"
ALIGN = "https://www.w3.org/TR/css-align-3/#align-by-baseline"
REF = "../reference/ref-filled-green-100px-square.xht"
REF_SHA = "b7d98bb3f8b7b70e8f76f0b7e99566bc09ca5e5cbae1cef571d7843be87da4f0"
PREFIX = "alignment/self-baseline/grid-self-baseline-changes-grid-area-size-"
GREEN, RED = [0, 128, 0], [255, 0, 0]
SQUARE = [0, 0, 100, 100, *GREEN]


class Panel(NamedTuple):
    digest: str
    inline: bool = False
    empty: bool = False
    evenly: bool = False
    gap: int = 0


AHEM = {
    PREFIX + "007.html": Panel("d3ac06b7fbe46ea4fc93837bdf444c576030fed4680aae6c735aaf02d734681d"),
    PREFIX + "008.html": Panel("b3a083cda50630fac404c3a1d167b96d3611a0b951355182e9fb69c4802cdce8", evenly=True),
    PREFIX + "009.html": Panel("f874c3b35c7a33f5ea2d80c66852cc2eb1884a0d2bbd2bdec8bc188c05b00cc8", empty=True),
    PREFIX + "010.html": Panel("87ec4aaf77548a9f24f6de224816232984b6a377514f14fdfe34a685f4b2151d", inline=True),
    PREFIX + "011.html": Panel("10dc523ee7514e91d3ab75ad6bb3825221ce0ef79c82681fcba9319da2775842", inline=True, gap=20),
    PREFIX + "012.html": Panel("2db19fcb311116c19256b8eee352cf02d2a68ae9a65ecda9ce1c30bf726472d5",
                               inline=True, empty=True),
}


def _reviewed(grid, name, digest):
    path = grid / name
    return path.is_file() and sha256(path.read_bytes()).hexdigest() == digest


def _children(panel):
    result = []
    for i, (column, row, em, words) in enumerate([(1, 1, 10, [20, 40, 20]), (1, 2, 20, [20]), (2, 1, 10, [20, 10])]):
        css = f"grid-column-start:{column};grid-row-start:{row};writing-mode:vertical-lr"
        if panel.empty and not i:
            result.append(dict(declarations=css, width=40, height=40, fill_r=0, fill_g=128, fill_b=0))
        else:
            result.append(dict(declarations=css, min_content=max(words), max_content=sum(words)+(len(words)-1)*em,
                               space_width=em, line_height=em, vertical=True, vertical_rl=False, sideways=False,
                               glyph_r=0, glyph_g=128, glyph_b=0, **{f"word_{k}": w for k, w in enumerate(words)}))
    return result


def _backdrop(panel):
    # Independent transcription of the pinned .block reds (br-separated
    # Ahem runs have 10px line-height unless .big is present).
    big = 10 if panel.empty and panel.inline else 20
    x = 18 if panel.evenly else 0
    if panel.empty:
        rows = [(10, 0, 40, 40), *((50, y, 10, 10) for y in (0, 10, 30))]
    elif panel.gap or panel.evenly:
        last = 72 if panel.evenly else 55
        rows = [(x+5, 0, 30, 10), (x+5, 10, 30, 10), (last, 0, 10, 10), (last, 10, 10, 10),
                (x+15, 20, 10, 10), (x+15, 30, 10, 10), (last, 30, 10, 10)]
    else:
        rows = [(5, 0, 40, 10), (5, 10, 40, 10), (15, 20, 10, 10), (15, 30, 10, 10), (35, 30, 10, 10)]
    rows.append((x, 50, big, big))
    return [SQUARE, *[list(rect)+RED for rect in rows]]


def paint(panel, under):
    # vertical-lr: the alphabetic baseline is .2em from the left. Empty
    # items synthesize from the line-under border edge instead. In 50px
    # rows, XX XXXX XX wraps to three lines; XX X fits in one.
    shift = 20*under - (0 if panel.empty else 10*under)
    first = shift + (40 if panel.empty else 30)
    space = _float32((100-first-10)/3) if panel.evenly else 0
    def x(value):
        # The native wire round-trips 32-bit CSS coordinates at 9 digits.
        return float(format(_float32(value), ".9g"))
    start = _float32(space + shift)
    other = x(_float32(space + first) + space + panel.gap)
    tiles = ([[x(start), 0, 40, 40, *GREEN]] if panel.empty else
             [[x(start+i*10), 0, 10, length, *GREEN] for i, length in enumerate((20, 40, 20))])
    return tiles + [[x(space), 50, 20, 20, *GREEN], [other, 0, 10, 20, *GREEN], [other, 30, 10, 10, *GREEN]]


def _sample(rect):
    x, y, w, h, *color = rect
    return [ceil(x-.5), y, w, h, *color]


def _visible_red(rects):
    red = set()
    for rect in rects:
        x, y, w, h, *color = _sample(rect)
        cells = ((j, i) for j in range(y, y+h) for i in range(x, x+w))
        (red.update if color == RED else red.difference_update)(cells)
    return red


def expected(panel):
    backdrop = _backdrop(panel)
    actual = backdrop + paint(panel, .2)
    unmatched = _visible_red(actual)
    if not unmatched or _visible_red(backdrop + paint(panel, .5)):
        raise ValueError("central control does not explain the red mask")
    y, x = min(unmatched)
    display = "inline-grid" if panel.inline else "grid"
    extra = "column-gap:20px" if panel.gap else "justify-content:" + ("space-evenly" if panel.evenly else "start")
    context = dict(em=10, available_width=784, body_strut=True) if panel.inline else dict(width=100, height=100, em=10)
    row = dict(kind="reftest", property="", expected=[], context=context, reference=REF,
               declarations=f"display:{display};grid-auto-rows:50px;{extra};justify-items:baseline",
               children=_children(panel), backdrop=backdrop, expected_rectangles=[SQUARE], actual=actual,
               differing_pixels=len(unmatched), first_difference=dict(x=x, y=y, actual=RED, expected=GREEN))
    if panel.evenly:
        row.update(coverage=list(map(_sample, actual)), sampling="1x solid rectangles, pixel centers")
    return row


def check_ahem(case, panel):
    return ({k: v for k, v in case.items() if k not in {"id", "file", "line", "status"}} == expected(panel))


def verify(grid, checks):
    proofs = {}
    common = dict(spec=SPEC, alignment_spec=ALIGN, note="docs/grid-justify-baseline.md")
    for c in checks:
        if c.get("status") != "failed" or "id" not in c:
            continue
        if (panel := AHEM.get(c.get("file"))):
            if (_reviewed(grid, c["file"], panel.digest) and _reviewed(grid, REF, REF_SHA)
                    and check_ahem(c, panel)):
                proofs[c["id"]] = dict(common, rule="horizontal-grid-natural-alphabetic-baseline",
                                       first_item_shift=4 if panel.empty else 2,
                                       central_control_shift=10 if panel.empty else 5,
                                       comparison="full Ahem paint and independently visible red mask")
        elif c.get("file") == labels.TEST and _reviewed(grid, labels.TEST, labels.SHA):
            if details := labels.verify(c):
                proofs[c["id"]] = dict(common, rule="horizontal-grid-default-font-baseline", **details)
    return proofs
