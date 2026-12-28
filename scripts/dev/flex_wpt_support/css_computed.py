"""Computed style fixtures: CSS declarations and ancestor chains, not used sizes."""
import re

from grid_wpt_support.parsing_fixtures import properties
from grid_wpt_support.definition_sources import Statements
from .css_records import declaration, query

_BODY = re.compile(r'assert_equals\(\s*getComputedStyle\(body\)\.getPropertyValue\("([^"]+)"\),\s*"([^"]+)"\s*\);')


def inheritance(fixture, line, source):
    # inheritance-testcommon.js: assert_initial plus every container/target
    # read. For these non-inherited longhands "unset" must be exactly initial,
    # a stronger check than merely differing from the noninitial parent value.
    if fixture.parents["target"] is not fixture.ids["container"]:
        raise ValueError("unknown inheritance topology")
    parent, child = (declaration(fixture.target(k)) for k in ("container", "target"))
    program = Statements(source, line)
    while program.pos < len(program.tokens):
        number = program.lines[program.pos]
        program.expect("assert_not_inherited(")
        prop, initial, other = program.sequence(")")
        program.expect(";")
        if other == initial:
            raise ValueError("ambiguous inheritance check")
        for outer, inner, expected in (("", "initial", initial), ("initial", "", initial),
                                       ("initial", "unset", initial), (other, "", other),
                                       (other, "unset", initial), (other, "inherit", other)):
            chain = [parent + (f";{prop}:{outer}" if outer else "")]
            if inner:
                chain.append(child + f";{prop}:{inner}")
            yield query(number, "cascade", prop, chain, expected, label=f"{outer}/{inner}")


def _chains(fixture, element, parents, frames):
    style = fixture.style(element)
    if animation := style.pop("animation", None):
        # Constant keyframes: every point in this active interval has the
        # same property. Query that presentation style, not the base style.
        name, duration = animation.split()
        if duration != "1000s":
            raise ValueError("unrecognized presentation interval")
        style.update(frames[name])
    chain = [*parents, declaration(style)]
    yield element, chain
    for child in element.children:
        yield from _chains(fixture, child, chain, frames)


def _minima(fixture, line, source):
    html = fixture.path.read_text(encoding="utf-8")
    frames = {name: properties(css) for name, css in re.findall(
        r"@keyframes\s+([\w-]+)\s*\{\s*from,\s*to\s*\{([^{}]*)}\s*}", html)}
    nodes = [pair for child in fixture.stack[0].children
             for pair in _chains(fixture, child, [], frames)]
    if frames:
        ids = re.findall(r'\["([\w-]+)", "[^"]+"\]', source)
        test_nodes = {e.attrs.get("id"): chain for e, chain in nodes}
        for id_ in ids:
            for axis in ("Width", "Height"):
                expected, = re.findall(r"assert_equals\(getComputedStyle\(elm\)\.min" +
                                       axis + r', "([^"]+)"\);', source)
                yield query(line, "cascade", "min-" + axis.lower(), test_nodes[id_], expected,
                            label=id_)
    else:
        selector, = re.findall(r'document\.querySelectorAll\("\.([\w-]+)"\)', source)
        expected = re.findall(r'computed:\s*"([^"]+)"', source)
        selected = [chain for e, chain in nodes if selector in e.attrs.get("class", "").split()]
        for i, (chain, value) in enumerate(zip(selected, expected, strict=True)):
            for axis in ("Width", "Height"):
                if f"getComputedStyle(testElement).min{axis}, tests[testNo].computed" not in source:
                    raise ValueError("unrecognized auto minimum assertion")
                yield query(line, "cascade", "min-" + axis.lower(), chain, value, label=f"#{i}")


def computed(fixture, line, source):
    if ".minWidth" in source:
        if source.count("assert_") != 2:
            raise ValueError("unrecognized additional minimum assertions")
        yield from _minima(fixture, line, source)
        return
    matches = list(_BODY.finditer(source))
    if not matches or len(matches) != source.count("assert_") or "var body = document.body;" not in source:
        raise ValueError("unrecognized computed style assertion")
    inputs = [declaration(fixture.rules.get("html", {})), declaration(fixture.rules["body"])]
    for match in matches:
        yield query(line + source[:match.start()].count("\n"), "cascade", match[1], inputs, match[2])
