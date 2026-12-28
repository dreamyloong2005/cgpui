"""Standalone CSSOM and fractional-track regression probes. No JavaScript execution."""
import re

from .definition_sources import Statements
from .harness_boxes import boxes
from .parsing_cases import TRACKS, case
from .parsing_fixtures import Fixture
from .parsing_literals import unquote


class InlineFixture(Fixture):
    def handle_starttag(self, tag, attrs):
        data = dict(attrs)
        if tag not in {"html", "head", "body", "title", "meta", "link", "script", "div"}:
            raise ValueError("unsupported inline fixture markup")
        if tag == "script":
            if data and data not in ({"src": "/resources/testharness.js"},
                                      {"src": "/resources/testharnessreport.js"}):
                raise ValueError("unexpected script")
        elif tag == "div":
            if data.keys() - {"style", "id"} or data.get("id") in self.ids:
                raise ValueError("unsupported probe div or duplicate ID")
        elif tag == "link":
            if data.get("rel") != "help":
                raise ValueError("unknown linked content")
        elif any(k.startswith("on") or k == "style" for k in data):
            raise ValueError("unsupported host attribute")
        super().handle_starttag(tag, attrs)


def _important(source, script):
    script.expect("test(()=>{")
    line = script.lines[script.pos]
    script.expect("assert_equals(target.style.grid,")
    expected = unquote(script.pop())
    script.expect(");});")
    css = source.ids["target"].attrs["style"]
    if not re.fullmatch(r"\s*grid\s*:[^;!]+!\s*important\s*;?\s*", css, re.I):
        raise ValueError("unexpected priority declaration")
    yield case(line, "specified", css, "grid", expected)


def _assignment(line, key, text, expected):
    if not isinstance(text, str) or not text or any(c in text for c in ";!\x1e\0"):
        raise ValueError("invalid single CSSOM assignment")
    return case(line, "assigned", property=key, expected=expected,
                underlying="specified", to=key + ":" + text)


def _mixed(source, script):
    if source.target():
        raise ValueError("unexpected existing declarations")
    script.expect('"use strict";const el = document.getElementById("target");const values = [')
    pairs = []
    while not script.take("]"):
        line = script.lines[script.pos]
        pair = script.value(0)
        if not isinstance(pair, list) or len(pair) != 2 or not all(isinstance(x, str) for x in pair):
            raise ValueError("expected [input, serialization]")
        pairs.append((line, *pair))
        if not script.take(","):
            script.expect("]")
            break
    script.expect(""";for (const [value, expected] of values) {
      test(() => {
        el.style.gridTemplateColumns = "";
        el.style.gridTemplateColumns = value;
        assert_not_equals(el.style.gridTemplateColumns, "", "The declaration is retained");
      }, `grid-template-columns accepts ${JSON.stringify(value)}`);
      test(() => {
        el.style.gridTemplateColumns = "";
        el.style.gridTemplateColumns = value;
        assert_equals(el.style.gridTemplateColumns, expected);
      }, `grid-template-columns serializes ${JSON.stringify(value)}`);
    }
    test(() => {
      el.style.gridTemplateRows = "";
      el.style.gridTemplateRows = """)
    row = unquote(script.pop())
    script.expect(";")
    row_line = script.lines[script.pos]
    script.expect("assert_equals(el.style.gridTemplateRows,")
    result = unquote(script.pop())
    script.expect(');}, "grid-template-rows keeps mixed length + calc()");')
    for line, text, expected in pairs:
        query = _assignment(line, TRACKS[0], text, expected)
        yield {**query, "kind": "retained", "expected": ["nonempty"]}
        yield query
    yield _assignment(row_line, TRACKS[1], row, result)


def _fractional(source, script):
    root = source.ids["target"]
    if (source.parents["target"].attrs or root.text.strip() or len(root.children) != 3 or
            any(node.attrs or node.children or node.text.strip() for node in root.children) or
            set(source.target()) != {"display", "grid-template-columns", "width"}):
        raise ValueError("expected three empty grid items")
    script.expect("test(()=>{const [a,b,c] = document.getElementById('target').children;")
    checks = []
    for index, name in enumerate("abc", 1):
        line = script.lines[script.pos]
        script.expect(f"assert_equals({name}.getBoundingClientRect().width,")
        width = script.value(0)
        if type(width) is not int:
            raise ValueError("expected integer width")
        script.expect(");")
        # assert_equals, not checkLayout's one-pixel tolerance.
        checks.append(dict(index=index, key="width", value=width, line=line,
                           mode="css", authored=str(width)))
    script.expect("});")
    yield case(checks[0]["line"], "geometry", checks=checks, **boxes(source, "target", {}))


PROBES = {
    "grid-important.html": _important,
    "grid-template-columns-mixed-calc.html": _mixed,
    "grid-tracks-fractional-fr.html": _fractional,
}


def extract(path):
    source = InlineFixture(path)
    (line, code), = source.scripts
    if set(source.ids) != {"target"}:
        raise ValueError("unexpected target")
    script = Statements(code, line)
    yield from PROBES[path.name](source, script)
    if script.pos != len(script.tokens):
        raise ValueError("trailing statements")
