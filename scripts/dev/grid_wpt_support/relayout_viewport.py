"""Translate two reviewed resize scripts to ordered native measurements.

The input contains authored sizes and writes only. Native hosts supply the
one-rule query and inline formatting contexts; no browser geometry is used.
"""
import re

from . import boxes
from .definition_sources import Statements
from .fixtures import Fixture as Html
from .harness_sources import declarations
from .parsing_cases import case
from .parsing_fixtures import Fixture
from .parsing_literals import unquote


def _rules(css):
    selector = re.compile(r"([.#]?[a-z]+)\s*\{([^{}]*)\}")
    if selector.sub("", css).strip():
        raise ValueError("unsupported resize stylesheet")
    rules = {}
    for match in selector.finditer(css):
        if match[1] in rules:
            raise ValueError("duplicate resize rule")
        rules[match[1]] = declarations(match[2])
    return rules


def _finish(script):
    script.expect("},")
    unquote(script.pop())
    script.expect(");")
    if script.pos != len(script.tokens):
        raise ValueError("unconsumed resize statements")


def _integer(script, limit=10000):
    token = script.pop()
    if not token.isdecimal() or int(token) > limit:
        raise ValueError("expected a bounded integer")
    return int(token)


def _measure(script):
    script.expect("assert_equals(container.offsetWidth,")
    width = _integer(script)
    script.expect("); assert_equals(panel.offsetHeight,")
    height = _integer(script)
    script.expect(");")
    return f"{width} {height}"


def _chain(script, styles, threshold):
    script.expect("""subgrid.innerHTML = '<div class="grid">'.repeat(""")
    depth = _integer(script, 20)
    script.expect(""") + '<div id="box"></div><div id="container"><div id="panel"></div></div>'
                  + '</div>'.repeat(""")
    if not depth or _integer(script, 20) != depth:
        raise ValueError("unbalanced nested grid chain")
    script.expect(");")
    if (styles[".grid"] != {"display": "grid"} or
            styles["#subgrid"] != {"display": "grid", "grid-template-columns": "subgrid"} or
            styles["#box"].keys() != {"width", "height"} or
            styles["#panel"].keys() != {"height"} or styles["#grid"].keys() != {"width"} or
            styles["#container"] != {"container-type": "inline-size", "width": "100%"}):
        raise ValueError("unsupported inline-size container or nested grid")
    panel = dict(height=boxes.px(styles["#panel"]["height"]), hide_below=threshold)
    # The empty template reserves a protocol child count for a block host.
    host = dict(template="", width_percent=100, children=[panel])
    children = [boxes.dimensions(styles["#box"]), host]
    for _ in range(depth):
        children = [dict(template=boxes.template(styles[".grid"]), children=children)]
    return [dict(template=boxes.template(styles["#subgrid"]), children=children)]


def query(path):
    doc = Html(path, path.parents[1])
    if (doc.stack or [n["parent"] for n in doc.nodes] != [-1, 0] or
            [n["attrs"] for n in doc.nodes] != [{"id": "grid", "class": "grid"}, {"id": "subgrid"}] or
            any(n["tag"] != "div" or n["text"].strip() for n in doc.nodes)):
        raise ValueError("expected a grid with one empty column subgrid")
    css, = doc.css
    before, condition = css.split("@container")
    match = re.fullmatch(r"\s*\(width\s*<\s*(\d+px)\)\s*\{\s*#panel\s*\{([^{}]*)\}\s*\}\s*",
                         condition)
    if not match or declarations(match[2]) != {"display": "none"}:
        raise ValueError("expected the inline-size query hiding a panel")
    rules = _rules(before)
    code, = doc.scripts
    script = Statements(code, path.read_text(encoding="utf8").split(code, 1)[0].count("\n") + 1)
    script.expect("""test(()=>{
                    const grid=document.querySelector("#grid");
                    const subgrid=document.querySelector("#subgrid");""")
    children = _chain(script, rules, boxes.px(match[1]))
    script.expect("""const container=document.querySelector("#container");
                    const panel=document.querySelector("#panel");""")
    line = script.lines[script.pos]
    initial = _measure(script)
    script.expect("const iterations=")
    count = _integer(script, 32)
    script.expect("; for(let i=0; i<iterations; ++i){")
    writes, checks = [], []
    for _ in range(2):
        script.expect("grid.style.width=")
        writes.append(str(boxes.px(unquote(script.pop()))))
        script.expect(";")
        checks.append(_measure(script))
    script.expect("}")
    _finish(script)
    if not count:
        raise ValueError("missing resize iterations")
    widths = [str(boxes.px(rules["#grid"]["width"])), *writes * count]
    return case(line, "relayout", boxes.template(rules[".grid"]), "query-resize",
                " ".join([initial, *checks * count]), to="\x1e".join(widths), children=children,
                phases=len(widths), assertions=2 * len(widths), measurement="offsetWidth offsetHeight")


def _offset(script):
    script.expect("assert_equals(inlineblock.offsetTop,")
    offset = _integer(script)
    script.expect(",")
    if not isinstance(script.value(0), str):
        raise ValueError("expected inline-block assertion description")
    script.expect(");")
    return str(offset)


def inline(path):
    frame, = re.findall(r'<iframe id="frame" style="([^"]+)"></iframe>', path.read_text(encoding="utf8"))
    frame = declarations(frame)
    (line, code), = Fixture(path).scripts
    script = Statements(code, line)
    script.expect("const IFRAME_HTML=")
    content = script.pop()
    sheet, tree = content.split("</style>")
    markup = r"\s*<div id=wrap>\s*<div class=inlineblock>\s*<div class=grid>\s*" \
             r"<div class=item></div>\s*</div>\s*</div>\s*</div>`"
    if (not sheet.startswith("`<!doctype html><meta charset=utf-8><style>") or
            not re.fullmatch(markup, tree)):
        raise ValueError("unexpected baseline iframe")
    rules = _rules(sheet.split("<style>")[1])
    if (frame.get("border") != "0" or rules["body"] != {"margin": "0"} or
            rules[".inlineblock"] != {"display": "inline-block", "background": "blue"} or
            rules[".grid"] != {"display": "grid"} or
            rules[".item"].keys() != {"height", "aspect-ratio"}):
        raise ValueError("unsupported baseline measurement host")
    script.expect("""; promise_test(async()=>{
        const frame=document.getElementById('frame'); frame.srcdoc=IFRAME_HTML;
        await new Promise(r=>{frame.onload=r;});
        const doc=frame.contentDocument;
        const inlineblock=doc.querySelector('.inlineblock');""")
    line = script.lines[script.pos]
    initial = _offset(script)
    script.expect("frame.style.height=")
    resized = boxes.px(unquote(script.pop()))
    script.expect(";")
    second = _offset(script)
    script.expect("""const wrap=doc.getElementById('wrap');
                  wrap.appendChild(doc.createElement('span'));""")
    third = _offset(script)
    _finish(script)
    context = dict(frame_width=boxes.px(frame["width"]), frame_height=boxes.px(frame["height"]),
                   new_height=resized)
    return case(line, "relayout", boxes.template(rules[".grid"]), "inline-baseline",
                f"{initial} {second} {third}", context=context, children=[boxes.dimensions(rules[".item"])],
                phases=3, assertions=3, measurement="inline-block offsetTop")
