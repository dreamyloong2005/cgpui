"""Single-column table grid items. No browser table or layout measurements.

Only reviewed text-only cells (including a CSS anonymous cell), one optional
top caption and at most one row. No colspans, rowspans or mixed content.
"""
from hashlib import sha256
import re

from . import boxes, protocol
from .definition_sources import Statements
from .harness_sources import declarations
from .parsing_cases import case
from .parsing_literals import unquote

STATIC = "table-grid-item-005.html"
DYNAMIC = {f"table-grid-item-dynamic-{n:03d}.html" for n in range(1, 5)}
DIGESTS = {
    STATIC: "55bced259bbd5e9dd5350eff62773bf655124c99297b76cefd3fb8a9005e51bd",
    "table-grid-item-dynamic-001.html": "b3797d9e8a3e6cd81e8cd34c7f5da305363260e5eeb822d925fdc569dc521b55",
    "table-grid-item-dynamic-002.html": "7af410f62176ebfde117f92c8a73af76dd088b3535891808b002a3a6dd479f35",
    "table-grid-item-dynamic-003.html": "8ee294dbaeee168cb0da6e17d159e3527faa5d3822248939fb990665b79d4e14",
    "table-grid-item-dynamic-004.html": "1803362d972f12897ec6f5a433bb9fd6df38b8f355380d31672be189bac63217",
    "table-grid-item-dynamic-001-ref.html": "7b7d704318c927a62383d1bfe163f43eb10971e0aec229fa9ae1f8c288c7774a",
    "table-grid-item-dynamic-002-ref.html": "64e7ff0aa83af54c0642e22f0952d4bd24a6982618da19b9ac8354de580dc8f2",
    "table-grid-item-dynamic-003-ref.html": "e83b3edeffd090820b478969c5106f1985bc974fda9963fe6b2fa33555a4903b",
    "table-grid-item-dynamic-004-ref.html": "2eabc097826c5e9da113cd7f0a41dc7f1a500bb5bfeebb16159dcc1072fca4f0",
}
COLORS = {"lime": (0, 255, 0), "yellow": (255, 255, 0), "red": (255, 0, 0), "grey": (128, 128, 128)}


def _source(path):
    data = path.read_bytes()
    if sha256(data).hexdigest() != DIGESTS.get(path.name):
        raise ValueError("unreviewed table-item fixture")
    return data.decode("utf8")


def _rules(source):
    sheet, = re.findall(r"<style>(.*?)</style>", source, re.S)
    selectors = re.compile(r"([.a-z,]+)\s*\{([^{}]*)\}")
    rules = {}
    if selectors.sub("", sheet).strip():
        raise ValueError("unsupported table selector")
    for m in selectors.finditer(sheet):
        if m[1] in rules:
            raise ValueError("duplicate table selector")
        rules[m[1]] = declarations(m[2])
    return rules


def _fill(style):
    color = style.get("background-color", style.get("background"))
    if not color:
        return {}
    if color not in COLORS:
        raise ValueError("unsupported table color")
    return dict(zip(("fill_r", "fill_g", "fill_b"), COLORS[color], strict=True))


def _item(caption, cell, *, anonymous=False, header=False, background=None, **item):
    labels, children = [], []
    if caption:
        labels.append(" ".join(caption.split()))
        children.append(dict(caption=True, **_fill(background or {})))
    if cell:
        labels.append(" ".join(cell.split()))
        # Initial HTML table border-spacing and td/th padding. A CSS
        # display:table on a div does not receive the UA table rules.
        children.append(dict(header=header, spacing=0 if anonymous else 2,
                             cell_padding=0 if anonymous else 1))
    if not labels or not all(s and s.isascii() and s.isprintable() for s in labels):
        raise ValueError("missing plain cell or caption text")
    return "\x1e".join(labels), [dict(template="", children=children, **item)]


def static_cases(source):
    rules = _rules(source)
    grid, item, cap = (rules[k] for k in (".grid", ".item", "caption"))
    if (grid.get("display") != "grid" or item.get("display") != "table" or
            grid.keys() != {"display", "width", "height", "border", "background"} or
            item.keys() != {"display", "background"} or cap.keys() != {"background"}):
        raise ValueError("unsupported table-grid-item styles")
    border = boxes.px(grid["border"].split()[0])
    frame = {f"border_{s}": border for s in ("left", "right", "top", "bottom")}
    frame.update(width=boxes.px(grid["width"]), height=boxes.px(grid["height"]), **_fill(grid))
    code, = re.findall(r"<script>(.*?)</script>", source, re.S)
    script = Statements(code, source.split(code, 1)[0].count("\n") + 1)
    script.expect('test(_=>{for(let t of Array.from(document.body.querySelectorAll(".item"))){')
    checks = []
    for axis in ("width", "height"):
        line = script.lines[script.pos]
        script.expect(f"assert_equals(t.offset{axis.title()},")
        value = script.pop()
        if not value.isdecimal():
            raise ValueError("expected integer table offset")
        script.expect(",")
        unquote(script.pop())
        script.expect(");")
        checks.append(dict(line=line, index=1, key=axis, mode="offset", value=int(value)))
    script.expect("}},")
    unquote(script.pop())
    script.expect(");")
    if script.pos != len(script.tokens):
        raise ValueError("unexpected table assertions")
    _, *grids = source.split('<div class="grid">')
    result = []
    for segment in grids:
        body = re.split(r"<p>|<script>", segment, 1)[0].strip()
        anonymous = re.fullmatch(r'<div class="item">([^<]+)</div>\s*</div>', body)
        table = re.fullmatch(r'<table class="item">\s*<caption>([^<]+)</caption>\s*'
                             r'(?:<tr><td>([^<]+)</td></tr>\s*)?</table>\s*</div>', body)
        if not anonymous and not table:
            raise ValueError("expected a single caption and/or table cell")
        args = (None, anonymous[1]) if anonymous else table.groups()
        labels, children = _item(*args, anonymous=bool(anonymous), background=cap, **_fill(item))
        result.append(case(checks[0]["line"], "geometry", boxes.template(grid), "table-item",
                           context=frame.copy(), underlying=labels, children=children,
                           checks=[c.copy() for c in checks], table_index=len(result)))
    if len(result) != 3 or len(result) != source.count('class="item"'):
        raise ValueError("missing table grid items")
    return result


def cases(path):
    return static_cases(_source(path))


def _mutation(code, frame):
    script = Statements(code, 1)
    script.expect('onload=function(){let grid=document.querySelector("div");')
    write = ""
    if script.take("let"):
        script.expect('table=grid.querySelector("table");grid.getBoundingClientRect();table.style.minHeight=')
        value = unquote(script.pop())
        if boxes.px(value) <= 0:
            raise ValueError("invalid resized table minimum")
        write = "min-height:" + value
    else:
        script.expect("grid.getBoundingClientRect();document.body.style.width=")
        width = re.fullmatch(r"([1-9]\d?)vw", unquote(script.pop()))
        if not width:
            raise ValueError("expected a narrower viewport-relative width")
        frame["narrow_vw"] = int(width[1])
        script.expect(';grid.getBoundingClientRect();document.body.style.width=""')
    script.expect(";}")
    if script.pos != len(script.tokens):
        raise ValueError("unsupported table relayout script")
    return write


def dynamic_case(source, mutation):
    rules = _rules(source)
    root, grid, table = (rules[k] for k in ("html,body", "div", "table"))
    font = re.fullmatch(r"(\d+px)/1 monospace", root.pop("font", ""))
    if (not font or root != {"color": "black", "background-color": "white", "padding": "0", "margin": "0"}
            or grid.get("display") != "grid" or grid.keys() - {"display", "background-color", "height"}
            or table.keys() - {"min-height", "margin-top", "height", "width", "padding-top",
                               "box-sizing", "background-color"}
            or table.get("box-sizing", "content-box") != "content-box"):
        raise ValueError("unsupported dynamic table styles")
    em = boxes.px(font[1])
    frame = dict(viewport_width=800, viewport_height=600, em=em, **_fill(grid))
    if "height" in grid:
        frame["height"] = boxes.px(grid["height"])
    tail = source.split("</style>", 1)[1]
    markup, *scripts = tail.split("<script>")
    if len(scripts) != int(mutation):
        raise ValueError("unexpected number of table scripts")
    write = ""
    if scripts:
        code, end = scripts[0].split("</script>")
        if end.strip():
            raise ValueError("trailing table markup")
        write = _mutation(code, frame)
    content = re.fullmatch(r"\s*<div>\s*<table>\s*(?:<caption>([^<]+)</caption>\s*)?"
                           r"<thead>\s*<tr>\s*<th>([^<]+)</th>\s*</tr>\s*</thead>\s*</table>\s*</div>\s*",
                           markup)
    if not content:
        raise ValueError("expected one table header")
    labels, children = _item(*content.groups(), header=True, monospace=True, line_height=em,
                             declarations=boxes.declarations(table, {"min-height", "width", "height"}),
                             margin_top=boxes.px(table.get("margin-top", "0px")),
                             padding_top=boxes.px(table.get("padding-top", "0px")), **_fill(table))
    return case(source.split("<table>")[0].count("\n")+1, "reftest", boxes.template(grid), "table-item",
                context=frame, children=children, underlying=labels, to=write,
                phases=1 if not mutation else 2 if write else 3)


def pair(grid, name, reference):
    if name not in DYNAMIC or reference != name.removesuffix(".html") + "-ref.html":
        raise ValueError("unexpected dynamic table reference")
    result = dynamic_case(_source(grid / name), True)
    target = dynamic_case(_source(grid / reference), False)
    if protocol.request(0, result) == protocol.request(0, target):
        raise ValueError("identical table reflow requests")
    return dict(result, reference=reference, reference_case=target)
