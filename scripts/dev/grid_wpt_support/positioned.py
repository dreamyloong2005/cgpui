"""Translate the pinned abspos/support/positioned-grid-descendants generator, not JS."""
from hashlib import sha256
from itertools import accumulate, combinations, product
import re

from .boxes import text_run
from .parsing_cases import case, unsupported

SUPPORT = {
    "js": "bdb8374118bdae6ff8f2942f72aff93053e8baf27e2c1b8a0a03432d1c3d6118",
    "css": "725c81d024dff015daf0acac57b764584d036b7c02b393103b7ececff008c6ca",
}
# The HTML is identical except for the assertion's prose and runTests arguments.
SHELL = "40923bc0ba850c0d55f7f0e07fc027287b209fca0721682057a141ee918a61ee"
FONT = {"font-family": "Ahem", "font-size": "25px", "line-height": "25px"}
COLS = tuple(accumulate([5, 200, 300, 65], initial=0))
ROWS = tuple(accumulate([20, 150, 100, 160], initial=0))


def matches(path):
    return path.parent.name == "abspos" and bool(re.fullmatch(
        r"(?:orthogonal-)?positioned-grid-descendants-0(?:0[1-9]|1[0-6])\.html", path.name))


def _read(path):
    for extension, digest in SUPPORT.items():
        helper = path.parent / "support" / ("positioned-grid-descendants." + extension)
        if sha256(helper.read_bytes()).hexdigest() != digest:
            raise ValueError("unexpected positioned descendants helper: " + extension)
    html = path.read_text(encoding="utf-8")
    html = re.sub(r'^<meta name="assert" content="[^<>"\n]*">$', "", html, flags=re.M)
    call = re.search(r"(?<=runTests\()\{([^{}]*)\}(?=\);)", html)
    if not call or sha256((html[:call.start()] + html[call.end():]).encode()).hexdigest() != SHELL:
        raise ValueError("unexpected positioned descendants HTML")
    values = {}
    for field in call[1].strip().removesuffix(",").split(","):
        assignment = re.fullmatch(
            r'\s*(left|right|top|bottom|orthogonal):\s*("auto"|0|[1-9][0-9]{0,5}|true)\s*', field)
        if not assignment or assignment[1] in values:
            raise ValueError("invalid or duplicate runTests argument")
        key, literal = assignment.groups()
        if (key == "orthogonal") != (literal == "true"):
            raise ValueError("unexpected runTests literal")
        values[key] = int(literal) if literal.isdecimal() else literal
    orthogonal = values.pop("orthogonal", None) is not None
    if set(values) != {"left", "right", "top", "bottom"}:
        raise ValueError("missing runTests inset")
    insets = {key: value for key, value in values.items() if value != '"auto"'}
    return html.count("\n", 0, call.start()) + 1, insets, orthogonal


def _expected(offsets, pair, start, end, intrinsic, static):
    """Translate only the JS dataset assertions. Never send these to the test host."""
    lo, hi = (offsets[n] for n in pair)
    size = intrinsic if start is None or end is None else max(0, hi - lo - start - end)
    offset = lo + start if start is not None else hi - end - size if end is not None else static
    return offset, size


def _grid(line, insets, orthogonal, cols, rows):
    # Root borders and margins lie outside the offsetParent padding origin.
    context = dict(width=550, height=400, padding_top=20, padding_right=15,
                   padding_bottom=10, padding_left=5, em=25)
    placement = (f"grid-column-start:{cols[0] or 'auto'};grid-column-end:{cols[1] % 4 or 'auto'};"
                 f"grid-row-start:{rows[0] or 'auto'};grid-row-end:{rows[1] % 4 or 'auto'}")
    font = FONT
    if orthogonal:
        placement += ";writing-mode:vertical-lr"
        font = {**FONT, "writing-mode": "vertical-lr"}
    children, checks = [], []
    for i in (1, 2):
        child = dict(declarations=placement, absolute=True, **insets, **text_run("XX", font))
        children.append(dict(declarations=f"grid-area:{i} / {i}", inline_anchor=True,
                             children=[child], **text_run("X\0XX", FONT)))
        x, width = _expected(COLS, cols, insets.get("left"), insets.get("right"),
                             25 if orthogonal else 50, COLS[i] + 50)
        y, height = _expected(ROWS, rows, insets.get("top"), insets.get("bottom"),
                              50 if orthogonal else 25, ROWS[i] + 25)
        for key, value in dict(x=x, y=y, width=width, height=height).items():
            attr = ("data-offset-" if key in ("x", "y") else "data-expected-") + key
            checks.append(dict(index=2 * i, key=key, value=value, mode="offset", line=line,
                               attribute=attr, authored=str(value)))
    return case(line, "geometry", "display:grid;grid:150px 100px / 200px 300px",
                context=context, children=children, checks=checks)


def cases(path):
    try:
        line, insets, orthogonal = _read(path)
        # Exactly colStart < colEnd, rowStart < rowEnd; 0 and 4 denote auto.
        pairs = list(combinations(range(5), 2))
        return [_grid(line, insets, orthogonal, cols, rows)
                for cols, rows in product(pairs, repeat=2)]
    except (OSError, ValueError) as error:
        return [unsupported(1, str(error))]
