"""Static snapshots for css/css-grid/alignment/support/style-change.js.

Read just the runTest statement forms used by the pinned fixtures. This is
not JS execution or a test of live style invalidation between layouts.
"""

from copy import deepcopy
from html.parser import HTMLParser
import math
from pathlib import Path
import re

from .parsing_literals import Literals, unquote

_SOURCES = {"/resources/testharness.js", "/resources/testharnessreport.js",
            "/resources/check-layout-th.js", "support/style-change.js"}
_PROPERTIES = {"alignItems": "align-items", "alignSelf": "align-self",
               "justifyItems": "justify-items", "justifySelf": "justify-self"}
_METRICS = {"data-expected-width", "data-expected-height", "data-offset-x", "data-offset-y"}


class _Scripts(HTMLParser):
    def __init__(self, path):
        super().__init__()
        self.scripts = []
        self.feed(path.read_text(encoding="utf-8"))
        self.close()

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if tag == "script" and "src" in attrs and attrs["src"] not in _SOURCES:
            raise ValueError("unknown external script in style-change fixture")
        if "onload" in attrs and attrs["onload"] not in (
                "runTest()", "document.fonts.ready.then(() => { runTest(); })"):
            raise ValueError("unknown style-change load handler")

    def handle_data(self, data):
        if self.cdata_elem == "script" and data.strip():
            self.scripts.append((data, self.getpos()[0]))


def _set_style(attrs, prop, value):
    if prop not in _PROPERTIES or value not in ("start", "end", "center", "stretch",
                                                "normal", "baseline"):
        raise ValueError(f"unsupported style change: {prop}={value}")
    key = _PROPERTIES[prop]
    # CSSStyleDeclaration assignment replaces an old value, including its
    # priority. Preserve unrelated inline widths, grid-area, etc.
    parts = attrs.get("style", "").split(";")
    kept = [s.strip() for s in parts if s.strip() and s.partition(":")[0].strip().lower() != key]
    attrs["style"] = "; ".join([*kept, f"{key}: {value}"]) + ";"


class _RunTest(Literals):
    def expect(self, *tokens):
        if not all(self.take(t) for t in tokens):
            raise ValueError(f"expected {' '.join(tokens)} in style-change script")

    def change(self, multiple, variables):
        self.expect("(")
        if not multiple:
            name = self.pop()
            self.expect(",")
        phase = unquote(self.pop())
        self.expect(",")
        if multiple:
            token = self.tokens[self.pos] if self.pos < len(self.tokens) else ""
            changes = variables[self.pop()] if token in variables else self.value(0)
        else:
            metric = unquote(self.pop())
            self.expect(",")
            changes = {name: {metric: self.value(0)}}
        self.expect(")", ";")
        return phase, changes


def _snapshot(nodes, by_id, phase, changes):
    if not re.fullmatch(r"[a-zA-Z_]\w*", phase) or not isinstance(changes, dict) or not changes:
        raise ValueError("invalid style-change phase")
    for name, updates in changes.items():
        if name not in by_id or not isinstance(updates, dict) or not updates:
            raise ValueError(f"invalid style-change target: {name}")
        attrs = by_id[name]
        attrs["class"] = (attrs.get("class", "") + " " + phase).strip()
        for key, value in updates.items():
            if key not in _METRICS or not isinstance(value, (float, int)) or not math.isfinite(value):
                raise ValueError(f"unsupported style-change attribute: {key}")
            attrs[key] = str(int(value) if value == int(value) else value)
    return "." + phase, deepcopy(nodes)


def stages(path: Path, nodes: list[dict]) -> list[tuple[str, list[dict]]]:
    """Return independent copies at each checkLayout call, preserving node IDs."""
    scripts = _Scripts(path).scripts
    if len(scripts) != 1:
        raise ValueError("expected one style-change script")
    script = _RunTest(*scripts[0])
    nodes = deepcopy(nodes)
    by_id = {}
    for node in nodes:
        if name := node["attrs"].get("id"):
            if name in by_id:
                raise ValueError(f"ambiguous style-change target: {name}")
            by_id[name] = node["attrs"]
    if script.take("setup"):
        script.expect("(", "{", "explicit_done", ":", "true", "}", ")", ";")
    script.expect("function", "runTest", "(", ")", "{")
    variables, snapshots = {}, []
    while not script.take("done"):
        token = script.pop()
        if token == "let":
            key = script.pop()
            if key in by_id or key in variables:
                raise ValueError(f"overlapping style-change binding: {key}")
            script.expect("=")
            variables[key] = script.value(0)
            # Some fixtures use JS automatic semicolon insertion after
            # a multiline object literal; require the line break.
            if not script.take(";") and (script.pos == len(script.lines) or
                                         script.lines[script.pos] == script.lines[script.pos - 1]):
                raise ValueError("expected end of style-change declaration")
        elif token in ("evaluateStyleChange", "evaluateStyleChangeMultiple"):
            phase, changes = script.change(token == "evaluateStyleChangeMultiple", variables)
            snapshots.append(_snapshot(nodes, by_id, phase, changes))
        elif token in by_id:
            script.expect(".", "style", ".")
            prop = script.pop()
            script.expect("=")
            _set_style(by_id[token], prop, unquote(script.pop()))
            script.expect(";")
        else:
            raise ValueError(f"unsupported style-change statement: {token}")
    script.expect("(", ")", ";", "}")
    if script.pos != len(script.tokens) or not snapshots:
        raise ValueError("unexpected trailing script or no style-change stages")
    return snapshots
