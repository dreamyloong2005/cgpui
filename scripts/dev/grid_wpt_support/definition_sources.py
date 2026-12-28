"""The literal statement forms used by WPT grid-definition/testing-utils."""
from hashlib import sha256
import re

from .parsing_fixtures import Fixture
from .parsing_literals import Literals, unquote

# Pin the audited helper: it assigns the two longhands independently and
# compares getComputedStyle using assert_in_array. Only the isolated, hash-checked replay host executes this helper.
HELPER = "4e65f98eaf7971466ba85a6ef43101754b5d47d4a2b40fef56594ccfe63d3f39"
LOCAL = """
var {style} = document.getElementById("grid");
function testGridTemplateColumnsRows(assignedValue, expectedValue = assignedValue) {
  test(function() {
    style.gridTemplateColumns = assignedValue;
    style.gridTemplateRows = assignedValue;
    assert_equals(style.gridTemplateColumns, expectedValue, "gridTemplateColumns");
    assert_equals(style.gridTemplateRows, expectedValue, "gridTemplateRows");
  }, `grid-template-columns: ${assignedValue}; and grid-template-rows: ${assignedValue};`);
}
"""


class Source(Fixture):
    helper = False
    ahem = False
    generated = False

    def handle_starttag(self, tag, attrs):
        d = dict(attrs)
        if tag == "br" and len(self.stack) > 1 and not attrs:
            self.stack[-1].text += "\0"
            return
        if tag not in {"html", "head", "body", "title", "meta", "link", "style", "div", "script"}:
            raise ValueError("unsupported definition markup")
        if any(k.startswith("on") for k in d):
            raise ValueError("event handlers are not static definitions")
        if tag == "script" and "src" in d:
            if d["src"] in {"support/testing-utils.js", "../grid-definition/support/testing-utils.js"}:
                path = self.path.parent / d["src"]
                if sha256(path.read_bytes()).hexdigest() != HELPER:
                    raise ValueError("unrecognized testing-utils.js")
                self.helper = True
            elif d["src"] not in ("/resources/testharness.js", "/resources/testharnessreport.js"):
                raise ValueError("unsupported script dependency")
        if tag == "link" and d.get("rel") == "stylesheet":
            if d["href"] == "/fonts/ahem.css":
                self.ahem = True
            elif d["href"] != "/css/support/grid.css":
                raise ValueError("unknown definition stylesheet")
        if tag == "div" and (d.keys() - {"class", "id"} or d.get("id") in self.ids):
            raise ValueError("unsupported definition div or duplicate id")
        super().handle_starttag(tag, attrs)

    def handle_data(self, data):
        if self.cdata_elem == "style":
            css = re.sub(r"/\*.*?\*/", "", data, flags=re.S)
            selectors = r"(?:[.#][\w-]+|#item::before)" if self.generated else r"[.#][\w-]+"
            if re.sub(selectors + r"\s*\{[^{}]*\}", "", css).strip() or "!" in css:
                raise ValueError("unknown selectors or priorities")
        super().handle_data(data)


class Statements(Literals):
    def expect(self, pattern):
        for token in Literals(pattern, 1).tokens:
            if not self.take(token):
                raise ValueError("unexpected statement, expected " + token)

    def read(self, helper):
        wrapped = self.take("setup")
        if wrapped:
            self.expect("({explicit_done:true});")
        if not helper:
            self.expect(LOCAL)
        if wrapped:
            self.expect("document.fonts.ready.then(()=>{")
        while self.pos < len(self.tokens):
            line = self.lines[self.pos]
            if wrapped and self.take("done"):
                self.expect("();});")
                if self.pos != len(self.tokens):
                    raise ValueError("trailing statements")
                return
            if helper and self.take("document"):
                self.expect(".getElementById(")
                target = unquote(self.pop())
                self.expect(").style.")
            elif not helper and self.take("style"):
                self.expect(".")
                target = "grid"
            else:
                if helper:
                    self.expect("TestingUtils.")
                name = self.pop()
                if name not in ("testGridTemplateColumnsRows", "testGridTemplateAreas"):
                    raise ValueError("unknown definition helper")
                self.expect("(")
                args = self.sequence(")")
                self.expect(";")
                yield line, name, args
                continue
            field = self.pop()
            self.expect("=")
            if unquote(self.pop()) != "":
                raise ValueError("unsupported style mutation")
            self.expect(";")
            yield line, "reset", [target, field]
        if wrapped:
            raise ValueError("missing done()")
