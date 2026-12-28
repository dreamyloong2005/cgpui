"""Older Grid WPT fixtures with local helper functions instead of testcommon."""

import re

from .parsing_cases import TRACKS, case, unsupported
from .parsing_fixtures import declarations, dimensions
from .parsing_literals import unquote

# Only match the static style assignments and getComputedStyle assertions
# inside the named helpers. Never follow arbitrary JS references or callbacks.
_STATEMENT = re.compile(
    r"""(?:(\w+)\.style\.(\w+)\s*=\s*"""
    r"""|assert_equals\(getComputedStyle\((\w+)\)\.(gridTemplateRows|gridTemplateColumns),\s*)"""
    r"""("(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*')""")
_PROPERTY = {"gridTemplateColumns": TRACKS[0], "gridTemplateRows": TRACKS[1],
             "justifyContent": "justify-content", "alignContent": "align-content"}


def _body(source, name):
    start = re.search(r"\bfunction\s+" + re.escape(name) + r"\s*\(", source)
    if not start:
        raise ValueError(f"missing helper definition for {name}")
    return source[start.end():].split("\n}", 1)[0]


def _context(style):
    result = dimensions(style)
    if font := style.get("font"):
        result["em"] = float(font.split("px")[0])
    return result


def _literal_assertions(fixture, line, source, helper, bad=None):
    styles = {}
    result = []
    for statement in _STATEMENT.finditer(_body(source, helper)):
        target, name, element, prop, literal = statement.groups()
        value = unquote(literal)
        if target:
            styles.setdefault(target, {})[_PROPERTY.get(name, name)] = value
            continue
        key = _PROPERTY[prop]
        if bad is not None:
            result.append(case(line, "invalid", f"{key}:{bad[TRACKS.index(key)]}", key, value))
            continue
        style = styles.get(element, fixture.target(element))
        css = declarations(style)
        if style.get(key) == "inherit":
            if helper != "testInherit" or "parentElement" not in styles:
                result.append(unsupported(line, "unknown inheritance source",
                                          declarations=css, property=key, expected=value))
                continue
            parent = styles["parentElement"]
            context = dimensions(parent, "parent_")
            context["em"] = _context(parent)["em"]
            result.append(case(line, "resolved", css, key, value, context=context,
                               underlying=declarations(parent)))
        elif helper == "testWrongCSSValue" and key in style:
            result.append(case(line, "invalid", f"{key}:{style[key]}", key, value))
        else:
            kind = "resolved" if style.get("display") == "grid" else "computed"
            result.append(case(line, kind, css, key, value, context=_context(style)))
    if not result:
        raise ValueError(f"missing literal getComputedStyle assertions in {helper}")
    return result


def _js_values(line, source, helper, args):
    # The JS helper supplies CSS defaults and resolves omitted expectation
    # parameters to the corresponding input value.
    style = {}
    for statement in _STATEMENT.finditer(_body(source, helper)):
        name = statement[2]
        if name:
            style[_PROPERTY.get(name, name)] = unquote(statement[5])
    style.update(zip(TRACKS, args[:2], strict=True))
    css = declarations(style)
    result = []
    for i, prop in enumerate(TRACKS):
        for j, kind in ((i + 2, "resolved"), (i + 4, "specified")):
            expected = args[j] if j < len(args) else args[i]
            result.append(case(line, kind, css, prop, expected, context=_context(style)))
    return result


def legacy(fixture, call, source):
    line, helper, args, _ = call
    if helper == "testGridDefinitionsSetJSValues":
        return _js_values(line, source, helper, args)
    if helper in ("testGridDefinitionsSetBadJSValues", "testDefaultValue", "testWrongCSSValue",
                  "testInitial", "testInherit"):
        bad = args if helper == "testGridDefinitionsSetBadJSValues" else None
        return _literal_assertions(fixture, line, source, helper, bad)
    if helper not in ("testGridColumnsValues", "testGridDefinitionsValues"):
        raise ValueError(f"unmatched WPT helper: {helper}")
    name, *expected = args
    style = fixture.target(name)
    if not style:
        raise ValueError(f"missing fixture: {name}")
    context = fixture.context(name)
    if helper == "testGridColumnsValues":
        # Unconstrained block grids fill the page; 800px exceeds every
        # item's max-content width. Constrained wrappers supply 10px.
        context.setdefault("width", 800)
    children = fixture.children(name)
    result = []
    for key, value in zip(TRACKS, expected):
        if style[key].startswith("-webkit-"):
            result.append(case(line, "invalid", f"{key}:{style[key]}", key, value))
        else:
            result.append(case(line, "resolved", declarations(style), key, value,
                               context=context, children=children))
    return result
