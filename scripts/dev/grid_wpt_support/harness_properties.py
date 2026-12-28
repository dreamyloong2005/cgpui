"""Static property-index tests, with CSSStyleDeclaration writes in source order."""
from hashlib import sha256
import re

from .boxes import root_box, text_run
from .definition_sources import Source, Statements
from .harness_boxes import grid_style
from .parsing_cases import TRACKS, case
from .parsing_literals import unquote

# Object.keys(data).forEach: re-enable display:grid, check existence and
# initial values, then check existence, specified and resolved getters for
# each pair. Neither the data nor the display tests are covered by this pin.
LOOP = "1417c34d11459dba56782344ad395fddbe4e43c7346b2ed1b70fe513cdf88179"


def _boxes(doc):
    grid = doc.ids["myDiv"]
    parent = doc.ids["container"]
    style = doc.style(grid)
    wrapper = doc.style(parent)
    font = re.fullmatch(r"([1-9]\d*px)/1 Ahem", style.get("font", ""))
    if (not doc.ahem or not font or doc.helper or len(doc.stack) != 1 or
            style.keys() - {"font", "justify-content", "align-content"} or
            wrapper.keys() != {"width", "height"} or grid.text.strip() or
            parent.text.strip() or parent.children != [grid] or not grid.children):
        raise ValueError("unexpected property probe container")
    text_style = {"font-family": "Ahem", "font-size": font[1], "line-height": font[1]}
    children = []
    for child in grid.children:
        if child.children or child.attrs or not re.fullmatch(r"[A-Z \t\n]+", child.text):
            raise ValueError("expected plain Ahem text")
        children.append(text_run(child.text, text_style))
    style["display"] = "grid"
    context = root_box(style, wrapper)
    context["em"] = context["ch"] = float(font[1][:-2])
    return style, dict(context=context, children=children)


def _display(line, program):
    s = Statements(program, line)
    s.expect("setup({explicit_done:true});document.fonts.ready.then(()=>{"
             "var myDiv=document.getElementById('myDiv')")
    while s.take("test"):
        line = s.lines[s.pos - 1]
        s.expect("(function(){myDiv.style.display=")
        value = unquote(s.pop())
        s.expect("assert_equals(myDiv.style.display,")
        expected = unquote(s.pop())
        s.expect(",")
        unquote(s.pop())
        s.expect(")},")
        unquote(s.pop())
        s.expect(")")
        yield case(line, "specified", "display:" + value, "display", expected)
    if s.pos != len(s.tokens):
        raise ValueError("unexpected display probe")


def _entries(script):
    seen = set()
    while not script.take("}"):
        line = script.lines[script.pos]
        token = script.pop()
        key = "initial" if token == "initial" else unquote(token)
        if key in seen or key.isdecimal() or key == "__proto__" or (seen and key == "initial"):
            raise ValueError("ambiguous property enumeration")
        seen.add(key)
        script.expect(":")
        yield line, key
        if script.take("}"):
            return
        script.expect(",")


def _property_cases(script, style, layout):
    inline = {"display": "grid"}
    script.expect("{")
    for line, prop in _entries(script):
        if not re.fullmatch("grid-[a-z-]+", prop):
            raise ValueError("expected Grid property")
        yield case(line, "property", property=prop, expected="present")
        script.expect("{")
        for line, key in _entries(script):
            if key == "initial":
                expected = unquote(script.pop())
            else:
                yield case(line, "property", property=prop, expected="present")
                script.expect("[")
                value = unquote(script.pop())
                script.expect(",")
                expected = unquote(script.pop())
                script.expect("]")
                if value:
                    if any(c in value for c in ";!"):
                        raise ValueError("expected one assignment")
                    inline.pop(prop, None)
                    inline[prop] = value
                elif prop == "grid-template":
                    for name in (*TRACKS, "grid-template-areas", prop):
                        inline.pop(name, None)
                else:
                    raise ValueError("unexpected CSSStyleDeclaration clear")
                css = ";".join(k + ":" + v for k, v in inline.items())
                yield case(line, "specified", css, prop, value, context=layout["context"])
            if prop in (*TRACKS, "grid-template"):
                yield case(line, "resolved", grid_style(style | inline), prop, expected, **layout)
            else:
                css = ";".join(k + ":" + v for k, v in inline.items())
                yield case(line, "computed", css, prop, expected, context=layout["context"])


def extract(path):
    doc = Source(path)
    (line, program), = doc.scripts
    display, marker, test = program.partition("void function(data){")
    loop, sep, table = test.partition("}(")
    if not marker or not sep or sha256(loop.encode()).hexdigest() != LOOP:
        raise ValueError("unexpected property helper")
    yield from _display(line, display)
    script = Statements(table, line + display.count("\n") + loop.count("\n"))
    yield from _property_cases(script, *_boxes(doc))
    script.expect(")done();});")
    if script.pos != len(script.tokens):
        raise ValueError("unexpected trailing statements")
