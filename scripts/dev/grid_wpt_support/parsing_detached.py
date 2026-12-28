"""Recognize a retained computed style read after clearing an element's children."""
import re

from .definition_sources import Statements
from .parsing_cases import case, unsupported
from .parsing_fixtures import Fixture
from .parsing_literals import unquote


class _Source(Fixture):
    def handle_starttag(self, tag, attrs):
        data = dict(attrs)
        if len(data) != len(attrs) or any(k.startswith("on") for k in data):
            raise ValueError("unsupported DOM attributes")
        if tag == "script":
            if data and data not in ({"src": "/resources/testharness.js"},
                                     {"src": "/resources/testharnessreport.js"}):
                raise ValueError("unknown script")
        elif tag == "link":
            if data.get("rel") not in ("help", "author") or data.get("href", "").startswith("/css/"):
                raise ValueError("unexpected stylesheet")
        elif tag == "div":
            if self.scripts or data not in ({}, {"id": "child"}):
                raise ValueError("unexpected style target")
        elif tag != "meta" and (tag not in ("html", "head", "body", "style") or data):
            raise ValueError("unexpected markup")
        super().handle_starttag(tag, attrs)

    def add_rules(self, source):
        if (self.rules or self.scripts or not re.fullmatch(
                r"\s*#child\s*\{\s*grid-template\s*:\s*\d+px\s*/\s*\d+px\s*;?\s*\}\s*", source)):
            raise ValueError("expected one grid-template rule on the child")
        super().add_rules(source)


def detached(path):
    try:
        fixture = _Source(path)
        document, = fixture.stack
        parent, = document.children
        child, = parent.children
        if (parent.attrs or child.attrs != {"id": "child"} or child.children
                or child.text.strip() or parent.text.strip()):
            raise ValueError("expected a single empty child")
        (line, source), = fixture.scripts
        script = Statements(source, line)
        script.expect("""
            test(() => {
              let styleDeclaration = window.getComputedStyle(document.getElementById("child"));
              document.querySelector("body > div:nth-child(1)").textContent = "";
        """)
        assertion = script.lines[script.pos]
        script.expect("assert_equals(styleDeclaration.gridTemplate,")
        expected = unquote(script.pop())
        script.expect(");});")
        if script.pos != len(script.tokens):
            raise ValueError("trailing script after style read")
        prop = "grid-template"
        return case(assertion, "detached", prop + ":" + fixture.style(child)[prop], prop, expected)
    except (KeyError, TypeError, ValueError, IndexError) as error:
        return unsupported(1, f"unsupported disconnected style fixture: {error}")
