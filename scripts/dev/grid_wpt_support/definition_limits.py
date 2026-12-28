"""Read grid-limits-001's two independent test() blocks without running JS."""
from hashlib import sha256
import re

from .definition_sources import Statements
from .parsing_cases import case
from .parsing_literals import unquote

# Exact markup: absolutely positioned grid with no insets, two empty children.
PREFIX = "cb92c9b8c91c0a4fe05608423769c2f269abf11cf1ae65c695bb2f95332ae61f"


def _write(script, name, prop):
    script.expect(f"{name}.style.{prop} =")
    value = unquote(script.pop())
    script.expect(";")
    if not re.fullmatch(r"repeat\([1-9][0-9]{0,4}, [0-9]+px\)|[0-9]+px|-?[0-9]+", value):
        raise ValueError("unexpected grid limit assignment")
    return re.sub("[A-Z]", lambda m: "-" + m[0].lower(), prop) + ":" + value


def extract(path):
    prefix, sep, source = path.read_text(encoding="utf-8").partition("<script>")
    if not sep or sha256(prefix.encode()).hexdigest() != PREFIX:
        raise ValueError("unrecognized overlarge grid structure")
    script = Statements(source, prefix.count("\n") + 1)
    for name in ("target", "child1", "child2"):
        script.expect(f'const {name} = document.querySelector("#{name}");')
    # removeAttribute('style') after each test clears all of the first test's writes.
    for explicit in (True, False):
        script.expect("test(()=>{")
        group = "gridTemplate" if explicit else "gridAuto"
        css = ["display:grid"] + [_write(script, "target", group + axis) for axis in ("Rows", "Columns")]
        children = [{}, {}]
        if not explicit:
            for n, edge in enumerate(("End", "Start")):
                children[n]["declarations"] = ";".join(
                    _write(script, "child" + str(n + 1), prop + edge) for prop in ("gridRow", "gridColumn"))
        script.expect("const height = getComputedStyle(target).height;"
                      "const width = getComputedStyle(target).width;")
        checks = []
        for key in ("height", "width"):
            line = script.lines[script.pos]
            script.expect(f"assert_equals({key},")
            text = unquote(script.pop())
            if not re.fullmatch(r"(0|[1-9][0-9]*)px", text):
                raise ValueError("expected a canonical integer px length")
            checks.append(dict(index=0, key=key, line=line, mode="css",
                               value=int(text[:-2]), authored=text[:-2]))
            script.expect(",")
            unquote(script.pop())
            script.expect(");")
        script.expect("target.removeAttribute('style');")
        if not explicit:
            script.expect("child1.removeAttribute('style');child2.removeAttribute('style');")
        script.expect("},")
        unquote(script.pop())
        script.expect(");")
        # Only fixed, intrinsic-size-independent tracks participate here.
        yield case(checks[0]["line"], "geometry", ";".join(css),
                   context=dict(absolute=True), children=children, checks=checks)
    script.expect("</script>")
    if script.pos != len(script.tokens):
        raise ValueError("unexpected statements after limit probes")
