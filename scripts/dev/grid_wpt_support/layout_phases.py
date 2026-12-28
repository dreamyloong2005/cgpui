"""Extract independent checkLayout snapshots; never execute a fixture script.

An observation contains the entire inert tree and its selector, not only the
changed nodes. This tests native layout for each state, not live invalidation.
"""
from copy import deepcopy
import re

from .definition_sources import Statements
from .parsing_literals import unquote

_SETUP = "setup({explicit_done:true});"
_READY = "document.fonts.ready.then(()=>{"
_SIZE = {"width": "width", "height": "height", "fontSize": "font-size", "margin": "margin"}
_METRICS = ("data-expected-width", "data-expected-height", "data-offset-x", "data-offset-y")
_TARGET = r"[.#]?[a-zA-Z_][\w-]*(?:\s*>\s*(?:\*|div))?"


def style(node, key, value):
    # Preserve priority, shorthand, removal and invalid assignment semantics
    # via CSSStyleDeclaration on the hidden cascade tree, not string appends.
    if not isinstance(value, str):
        raise ValueError("non-string style assignment")
    node.setdefault("style_changes", []).append((key, value))


def metric(node, key, value):
    if key not in _METRICS or not re.fullmatch(r"-?\d+(?:\.\d+)?", str(value)):
        raise ValueError("expected a numeric checkLayout attribute")
    node["attrs"][key] = str(value)


class Stages(Statements):
    def __init__(self, scripts, nodes):
        super().__init__("\n".join(scripts), 1)
        self.nodes = deepcopy(nodes)
        self.observations, self.done = [], False

    def starts(self, pattern):
        trial = Statements(pattern, 1).tokens
        return self.tokens[self.pos:self.pos + len(trial)] == trial

    def args(self, count):
        self.expect("(")
        values = self.sequence(")")
        self.expect(";")
        if count is not None and len(values) != count:
            raise ValueError("unexpected number of checkLayout helper arguments")
        return values

    def fields(self, data, keys):
        if not isinstance(data, dict) or data.keys() != set(keys.split()):
            raise ValueError("unexpected checkLayout data fields")
        return [data[k] for k in keys.split()]

    def by_id(self, name):
        matches = [n for n in self.nodes if n["attrs"].get("id") == name]
        if len(matches) != 1 or not name:
            raise ValueError("missing or ambiguous checkLayout id")
        return matches[0]

    def by_class(self, name):
        matches = [n for n in self.nodes if name in n["attrs"].get("class", "").split()]
        if not matches:
            raise ValueError("missing checkLayout class")
        return matches

    def check(self, selector, done=False):
        if self.done or not isinstance(selector, str) or not all(
                re.fullmatch(_TARGET, s.strip()) for s in selector.split(",")):
            raise ValueError("invalid checkLayout selector or premature done()")
        self.observations.append((selector, deepcopy(self.nodes)))
        self.done = done

    def read_check(self):
        self.expect("checkLayout(")
        selector = unquote(self.pop())
        done = True
        if self.take(","):
            done = self.take("true")
            if not done:
                self.expect("false")
        self.expect(")")
        self.check(selector, done)

    def direct(self):
        ready = self.starts(_READY)
        if ready:
            self.expect(_READY)
        if self.starts("document.body."):
            self.expect("document.body.")
            if self.pop() not in {"offsetLeft", "offsetHeight"}:
                raise ValueError("unsupported layout flush")
            self.expect(";")
        if self.take("for"):
            if self.starts("(let el"):
                self.expect('''(let el of document.querySelectorAll(".height200")) {
                             el.className = "height100"; }''')
                for node in self.by_class("height200"):
                    node["attrs"]["class"] = "height100"
            else:
                self.expect('''(const target of document.querySelectorAll(".target"))
                            target.style.height = ''')
                value = unquote(self.pop())
                self.expect(";")
                for node in self.by_class("target"):
                    style(node, "height", value)
        while not self.done:
            if self.starts("checkLayout("):
                self.read_check()
                if self.done:
                    if self.take(";") and self.take("done"):
                        self.expect("();")
                    break
            elif self.take("done"):
                self.expect("()")
                self.done = True
            else:
                if self.take("document"):
                    self.expect(".getElementById(")
                    node = self.by_id(unquote(self.pop()))
                    self.expect(")")
                else:
                    name = self.pop()
                    if not re.fullmatch(r"(?:grid|item)\d*", name):
                        raise ValueError("unsupported dynamic checkLayout statement")
                    node = self.by_id(name)
                self.expect(".")
                if self.take("setAttribute"):
                    self.expect("(")
                    key = unquote(self.pop())
                    self.expect(",")
                    metric(node, key, unquote(self.pop()))
                    self.expect(")")
                else:
                    self.expect("style.")
                    key = self.pop()
                    if key not in _SIZE:
                        raise ValueError("unknown inline size mutation")
                    self.expect("=")
                    style(node, _SIZE[key], unquote(self.pop()))
            self.expect(";")
        if ready:
            self.expect("})")
            self.take(";")

    def baseline(self):
        self.expect('''"use strict"; function runTests(){
                    let values = ["auto", "min-content", "max-content"];
                    let minValues = values.concat(["0px"]);''')
        grids = {}
        while self.take("var"):
            name = "grid" + str(len(grids) + 1)
            self.expect(f'{name} = document.getElementById("{name}");')
            grids[name] = self.by_id(name)
        self.expect("minValues.forEach(function(minValue){ values.forEach(function(maxValue){")
        for name in grids:
            self.expect(f'{name}.id = "{name}-" + minValue + "-" + maxValue')
            if self.pos >= len(self.lines) or self.lines[self.pos - 1] == self.lines[self.pos]:
                raise ValueError("missing end of id statement")
        for name in grids:
            self.expect(f'{name}.style.gridTemplateColumns = "minmax(" + minValue + ", " + maxValue + ")";')
        for name in grids:
            self.expect(f'checkLayout("#" + {name}.id, false);')
        self.expect("}); }); done(); }" + _READY + "runTests(); })")
        values = ("auto", "min-content", "max-content")
        for low in (*values, "0px"):
            for high in values:
                for name, node in grids.items():
                    node["attrs"]["id"] = f"{name}-{low}-{high}"
                    style(node, "grid-template-columns", f"minmax({low}, {high})")
                for node in grids.values():
                    self.check("#" + node["attrs"]["id"])
        self.done = True


def stages(scripts, nodes):
    s = Stages(scripts, nodes)
    if s.starts(_SETUP):
        s.expect(_SETUP)
    if s.starts('"use strict"; function runTests()'):
        s.baseline()
    elif s.starts("function runTests()"):
        from .layout_relations import read
        read(s)
    elif s.starts("test("):
        # This assertion is separate from (and in addition to) onload
        # checkLayout, so it must result in a second native query.
        s.expect("test(()=>{assert_equals(getComputedStyle(document.getElementById(")
        node = s.by_id(unquote(s.pop()))
        s.expect(")).gridTemplateColumns,")
        node["column_assertion"] = unquote(s.pop())
        s.expect(");},")
        unquote(s.pop())
        s.expect(");")
        s.read_check()
        s.take(";")
    elif s.starts("function") or s.starts('"use strict";'):
        from .layout_tables import read
        read(s)
    else:
        s.direct()
    if s.pos != len(s.tokens) or not s.observations or not s.done:
        raise ValueError("incomplete or additional checkLayout statements")
    return s.observations
