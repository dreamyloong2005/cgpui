"""Translate literal assert_equals CSSOM probes; never execute downloaded scripts."""
from pathlib import Path
import re

from . import parsing
from .harness_boxes import boxes, grid_style
from .harness_dispatch import probe_for
from .parsing_cases import TRACKS, case, unsupported
from .parsing_fixtures import Fixture
from .parsing_literals import Literals, unquote


def matches(path: Path) -> bool:
    path = Path(path)
    if probe_for(path):
        return True
    if path.parent.name == "subgrid":
        return path.name.startswith("grid-template-") or path.name == "placement-implicit-area-line-name-suffix.html"
    if path.parent.name not in ("css-grid", "layout-algorithm", "grid-definition"):
        return False
    return path.name in {
        "computed-grid-column.html", "grid-template-columns-rows-resolved-values-002.html",
        "grid-template-columns-rows-resolved-values-003.html", "grid-shorthand-001.html",
        "fit-content-track-sizing.html", "minmax-tracks-with-fixed-breadths.html",
        "automatic-minimum-size-clamped-to-fixed-max-track-sizing-function.html",
        "grid-spanning-items-unspanned-track-growth-limit-001.html",
        "flex-sizing-rows-min-max-height-002.html"}


def _computed(expr):
    match = re.fullmatch(r"(?:window\.)?getComputedStyle\((.+)\)(?:\.(\w+)|\[(.+)])", expr)
    if not match:
        raise ValueError("unsupported CSSOM accessor")
    name = match[1]
    if lookup := re.fullmatch(r"document\.getElementById\((.+)\)", name):
        name = unquote(lookup[1])
    prop = re.sub("[A-Z]", lambda m: "-" + m[0].lower(), match[2]) if match[2] else unquote(match[3])
    return name, prop


def _accessor(script):
    name = script.pop()
    script.expect("(")
    parameter = script.pop()
    script.expect(")", "{", "return")
    expr = script.until(";")
    script.expect("}")
    if expr == parameter + ".firstElementChild.getBoundingClientRect().height":
        return name, "item-height"
    expr = expr.replace(f"document.getElementById({parameter})", parameter)
    target, prop = _computed(expr)
    if target != parameter:
        raise ValueError("nonlocal CSSOM target")
    return name, prop


class _Script(Literals):
    def expect(self, *tokens):
        if not all(self.take(t) for t in tokens):
            raise ValueError(f"expected {' '.join(tokens)}")

    def until(self, token):
        start = self.pos
        while not self.take(token):
            self.pop()
        return "".join(self.tokens[start:self.pos - 1])


def _assertion(fixture, line, expr, value, accessors, aliases, styles):
    if helper := re.fullmatch(r"(\w+)\(([^()]+)\)", expr):
        name = helper[2]
        if name.startswith(("'", '"')):
            name = unquote(name)
        prop = accessors[helper[1]]
    elif offset := re.fullmatch(r"(\w+)\.offsetHeight", expr):
        name, prop = offset[1], "height"
    elif delta := re.fullmatch(r"(\w+)\.offsetTop-(\w+)\.offsetTop", expr):
        name, prop = delta[2], "y"
    else:
        name, prop = _computed(expr)
    name = aliases.get(name, name)
    style = styles.get(name, {})
    if prop in ("item-height", "height", "y"):
        index = int(prop == "item-height")
        if prop == "y":
            index = next(i for i, child in enumerate(fixture.ids[name].children, 1)
                         if child.attrs.get("id") == delta[1])
        check = dict(index=index, key="y" if prop == "y" else "height", value=float(value),
                     line=line, mode="exact" if prop == "item-height" else "offset")
        return case(line, "geometry", checks=[check], **boxes(fixture, name, style))
    if prop in TRACKS:
        root = fixture.target(name) | style
        if "zoom" in root:
            zoom = float(root["zoom"])
            if not 0 < zoom < float("inf"):
                raise ValueError("invalid CSS zoom")
            data = boxes(fixture, name, style, uniform_zoom=zoom)
            return case(line, "zoomed", property=prop, expected=value, **data)
        return case(line, "resolved", property=prop, expected=value, **boxes(fixture, name, style))
    css = grid_style(fixture.style(fixture.ids[name]) | style, prop in ("grid-column", "grid-row"))
    return case(line, "computed", css, prop, value)


def _translate(fixture, script):
    helpers, aliases, styles = {}, {}, {}
    while script.pos < len(script.tokens):
        if script.take("function"):
            name, prop = _accessor(script)
            helpers[name] = prop
        elif script.take("var"):
            var = script.pop()
            script.expect("=", "document", ".", "getElementById", "(")
            aliases[var] = unquote(script.pop())
            script.expect(")", ";")
        elif script.take("test"):
            script.expect("(", "(", ")", "=", ">", "{")
            while not script.take("}"):
                script.expect("assert_equals", "(")
                line = script.lines[script.pos - 2]
                expr = script.until(",")
                value = script.value(0)
                if script.take(","):
                    unquote(script.pop())
                script.expect(")", ";")
                try:
                    yield _assertion(fixture, line, expr, value, helpers, aliases, styles)
                except (ValueError, KeyError, StopIteration) as e:
                    yield unsupported(line, f"unhandled assertion: {e}")
            if script.take(","):
                unquote(script.pop())
            script.expect(")", ";")
        else:
            var = script.pop()
            script.expect(".", "style", ".", "grid", "=")
            styles.setdefault(aliases[var], {})["grid"] = unquote(script.pop())
            script.expect(";")


def _left_offsets(fixture, script):
    """Read a control value and a relative assertion against the same value."""
    script.expect("test", "(", "function", "(", ")", "{", "function")
    accessor = script.pop()
    script.expect("(", "sel", ")", "{", "var", "grid", "=", "document", ".",
                  "querySelector", "(", "sel", ")", ";", "var", "item", "=", "grid", ".",
                  "querySelector", "(")
    selector = unquote(script.pop())
    script.expect(")", ";", "return", "item", ".", "getBoundingClientRect", "(", ")",
                  ".", "left", "-", "grid", ".", "getBoundingClientRect", "(", ")",
                  ".", "left", ";", "}")
    probes = {}
    while script.take("var"):
        key = script.pop()
        script.expect("=", accessor, "(")
        target = unquote(script.pop())
        script.expect(")", ";")
        if not target.startswith("#") or not selector.startswith("."):
            raise ValueError("unrecognized target selector")
        parent = fixture.ids[target[1:]]
        child, = parent.children
        item, = child.children
        if selector[1:] not in item.attrs.get("class", "").split():
            raise ValueError("unexpected subgrid item")
        probes[key] = boxes(fixture, target[1:], {})
    results, values = [], {}
    while script.take("assert_equals"):
        line = script.lines[script.pos - 1]
        script.expect("(")
        key = script.pop()
        script.expect(",")
        token = script.pop()
        value = values[token] if token in values else float(token)
        values[key] = value
        script.expect(",")
        unquote(script.pop())
        script.expect(")", ";")
        check = dict(index=2, key="x", value=value, line=line, mode="exact")
        results.append(case(line, "geometry", checks=[check], **probes[key]))
    script.expect("}", ",")
    unquote(script.pop())
    script.expect(")", ";")
    if script.pos != len(script.tokens):
        raise ValueError("unexpected trailing script")
    return results


def cases(path: Path) -> list[dict]:
    if probe := probe_for(path):
        try:
            return list(probe(path)) or [unsupported(1, "missing probe assertions")]
        except (ValueError, KeyError, IndexError, TypeError) as error:
            return [unsupported(1, f"unsupported CSSOM probe: {error}")]
    if path.parent.name == "subgrid" and path.name.startswith("grid-template-"):
        return parsing.cases(path)
    fixture = Fixture(path)
    result = []
    for line, source in fixture.scripts:
        script = _Script(source, line)
        try:
            if script.tokens[:3] == ["test", "(", "function"]:
                result.extend(_left_offsets(fixture, script))
            else:
                result.extend(_translate(fixture, script))
        except (ValueError, KeyError, IndexError) as error:
            result.append(unsupported(line, f"unsupported testharness script: {error}"))
    return result or [unsupported(1, "no static CSSOM assertions")]
