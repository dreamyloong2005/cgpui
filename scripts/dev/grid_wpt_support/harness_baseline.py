"""An inline-flex baseline pair: one Ahem reference and one native Grid."""
import re

from . import boxes
from .definition_sources import Statements
from .harness_sources import Source
from .parsing_cases import case
from .parsing_literals import unquote


def _assertions(doc):
    script = Statements(doc.code, doc.line)
    script.expect("const ASCENT =")
    ascent = script.value(0)
    if type(ascent) is not int or not 0 < ascent < 1000:
        raise ValueError("unsupported baseline offset")
    script.expect("""; function baselineOf(element) {
                    return element.getBoundingClientRect().top + ASCENT;
                  } test(()=>{""")
    bindings = {}
    while script.take("const"):
        name = script.pop()
        if not re.fullmatch("[a-zA-Z]+Baseline", name) or name in bindings:
            raise ValueError("unknown or duplicate baseline variable")
        script.expect("= baselineOf(document.getElementById(")
        bindings[name] = doc.ids[unquote(script.pop())]
        script.expect("));")
    if sorted(bindings.values()) != [1, 3, 4]:
        raise ValueError("missing reference or Grid items")
    checks = []
    while not script.take("}"):
        op = script.pop()
        if op not in ("assert_equals", "assert_not_equals"):
            raise ValueError("unsupported baseline comparison")
        line = script.lines[script.pos - 1]
        script.expect("(")
        left = bindings[script.pop()]
        script.expect(",")
        right = bindings[script.pop()]
        script.expect(",")
        title = unquote(script.pop())
        script.expect(");")
        checks.append(dict(mode="rect-baseline", assertion=op, left=left, right=right,
                           ascent=ascent, line=line, title=title))
    script.expect(",")
    unquote(script.pop())
    script.expect('); document.querySelector(".wrapper").remove();')
    if not checks or script.pos != len(script.tokens):
        raise ValueError("missing assertions or unsupported baseline statements")
    return checks


def extract(path):
    doc = Source(path, allow_text=True)
    if (not doc.ahem or [n["tag"] for n in doc.nodes] != ["div", "span", "div", "div", "div"]
            or [n["parent"] for n in doc.nodes] != [-1, 0, 0, 2, 2]
            or doc.nodes[0]["attrs"] != {"class": "wrapper"}
            or any(doc.nodes[i]["text"].strip() for i in (0, 2))):
        raise ValueError("expected horizontal Ahem text and inline grid")
    wrapper = doc.style(0, {"display", "align-items", "font"})
    font = re.fullmatch(r"([1-9]\d?)px/1 Ahem", wrapper.get("font", ""))
    if not font or wrapper.get("display") != "inline-flex" or wrapper.get("align-items") != "baseline":
        raise ValueError("unexpected baseline alignment host")
    em = int(font[1])
    style = doc.style(2, {"display", "grid-template-columns", "grid-template-rows"})
    cols = style.get("grid-template-columns", "")
    if (style.get("display") != "inline-grid" or not re.fullmatch(r"\d+px \d+px", cols)
            or not re.fullmatch(r"\d+px", style.get("grid-template-rows", ""))
            or sum(map(boxes.px, cols.split())) + em > 784):
        raise ValueError("expected two fixed columns fitting on one flex line")

    def text(i):
        glyph = doc.nodes[i]["text"].strip()
        if not re.fullmatch("[A-Za-z]", glyph):
            raise ValueError("expected one Ahem glyph")
        item = doc.style(i, {"align-self"} if i != 1 else set())
        if item.get("align-self", "baseline") not in ("baseline", "last baseline"):
            raise ValueError("unexpected baseline item alignment")
        run = boxes.text_run(glyph, {"font-family": "Ahem", "font-size": f"{em}px",
                                    "line-height": f"{em}px"})
        return dict(declarations=boxes.declarations(item, boxes.ITEM), **run)

    grid = dict(template=boxes.template(style), children=[text(3), text(4)])
    checks = _assertions(doc)
    yield case(checks[0]["line"], "geometry", "display:grid", context=dict(baseline_pair=1, em=em),
               children=[text(1), grid], checks=checks, testharness_replay=True)
