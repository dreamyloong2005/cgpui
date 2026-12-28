"""Read literal Grid Lanes track lists and layout probes without running fixture JS."""
from pathlib import PurePosixPath
import re

from .definition_sources import Statements
from .lanes_probes import Document, matches
from .parsing_cases import TRACKS, unsupported
from .parsing_literals import unquote

_HELPER = """function checkTracks(id, property, expected, description) {
    test(() => {
        assert_equals(getComputedStyle(document.getElementById(id)).getPropertyValue(property), expected);
    }, description);
}"""


def _named(doc, script):
    script.expect(_HELPER)
    while script.take("checkTracks"):
        line = script.lines[script.pos - 1]
        script.expect("(")
        args = script.sequence(")")
        script.expect(";")
        if len(args) != 4 or not all(isinstance(s, str) for s in args) or args[1] not in TRACKS:
            raise ValueError("invalid checkTracks literal arguments")
        name, prop, expected, _ = args
        yield dict(doc.read(line, doc.ids[name], prop, expected), lane_read="#" + name)
    while script.take("test"):
        script.expect("(() => { assert_equals(")
        line = script.lines[script.pos - 2]
        script.expect("document.getElementById(")
        selector = "#" + unquote(script.pop())
        target = doc.ids[selector[1:]]
        script.expect(").offsetWidth,")
        value = script.pop()
        if not value.isdecimal():
            raise ValueError("expected an integer offsetWidth")
        script.expect("); },")
        unquote(script.pop())
        script.expect(");")
        yield dict(doc.read(line, target, "offsetWidth", value), lane_read=selector)


def _single(doc, script):
    script.expect("test(function() {")
    if script.take("const"):
        script.expect("container=document.querySelector(")
        selector = unquote(script.pop())
        if not re.fullmatch(r"[.#][\w-]+", selector):
            raise ValueError("expected a simple lane selector")
        target, = (i for i in range(len(doc.nodes)) if matches(doc.nodes, i, selector))
        script.expect("); const computedStyle=window.getComputedStyle(container); assert_equals(")
        line = script.lines[script.pos - 2]
        script.expect("computedStyle.getPropertyValue(")
        prop = unquote(script.pop())
        if prop not in TRACKS:
            raise ValueError("unexpected computed style read")
        script.expect("),")
        expected = unquote(script.pop())
    else:
        script.expect("let image=document.getElementById(")
        selector = "#" + unquote(script.pop())
        target = doc.ids[selector[1:]]
        script.expect("); assert_equals(")
        line = script.lines[script.pos - 2]
        script.expect("image.getBoundingClientRect().width / image.getBoundingClientRect().height,")
        expected = script.pop()
        if not expected.isdecimal():
            raise ValueError("expected an integer image ratio")
        prop = "rect-ratio"
    script.expect("); });")
    yield dict(doc.read(line, target, prop, expected), lane_read=selector)


def cases(path, name):
    try:
        doc = Document(path, path.parents[len(PurePosixPath(name).parts) - 1])
        script = Statements(doc.program, doc.line)
        translate = _named if script.tokens[:1] == ["function"] else _single
        result = list(translate(doc, script))
        if not result or script.pos != len(script.tokens):
            raise ValueError("missing probe assertions or trailing script")
        return result
    except (ValueError, KeyError, TypeError, IndexError, OSError) as exc:
        return [unsupported(1, f"unrecognized lane auto-repeat assertions: {exc}")]
