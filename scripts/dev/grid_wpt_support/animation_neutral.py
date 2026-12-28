"""Extract computed-value samples after changes to a neutral keyframe."""
import math
import re

from .parsing_cases import case
from .parsing_literals import unquote


def neutral_samples(script, fixture):
    """Accept only a paused two-keyframe animation and literal style changes.

    Every assert_equals checks interpolation against the *current* underlying
    value. These samples do not exercise a DOM's invalidation machinery.
    """
    def expect(*tokens):
        if not all(script.take(t) for t in tokens):
            raise ValueError("unrecognized neutral keyframe test")

    def number():
        value = script.value(0)
        if not isinstance(value, (float, int)) or not math.isfinite(value):
            raise ValueError("invalid keyframe time")
        return value

    expect("(", "(", ")", "=", ">", "{")
    target = script.pop()
    expect(".", "style", ".")
    key = script.pop()
    prop = re.sub("[A-Z]", lambda m: "-" + m[0].lower(), key)
    expect("=")
    start = unquote(script.pop())
    expect(";")
    if script.pop() not in ("var", "const", "let"):
        raise ValueError("expected a named animation")
    animation = script.pop()
    expect("=", target, ".", "animate", "(", "[", "{", "}", ",", "{", key, ":")
    end = unquote(script.pop())
    expect("}", "]", ",")
    duration = number()
    expect(")", ";", animation, ".", "pause", "(", ")", ";",
           animation, ".", "currentTime", "=")
    time = number()
    if not 0 <= time < duration:
        raise ValueError("animation outside active interval")
    expect(";")
    cases = []
    while not script.take("}"):
        if script.take(target):
            expect(".", "style", ".", key, "=")
            start = unquote(script.pop())
            expect(";")
            continue
        expect("assert_equals")
        line = script.lines[script.pos - 1]
        expect("(", "getComputedStyle", "(", target, ")", ".", key, ",")
        expected = unquote(script.pop())
        expect(")", ";")
        cases.append(case(line, "animation", f"{prop}:{start}", prop, expected,
                          to=f"{prop}:{end}", progress=time / duration,
                          context=fixture.context(target)))
    if script.take(","):
        unquote(script.pop())
    expect(")")
    if not cases:
        raise ValueError("no neutral keyframe assertions")
    return cases
