"""Translate parsing-testcommon, computed-testcommon and shorthand-testcommon."""
import re

from grid_wpt_support.parsing_literals import Literals
from .css_records import declaration, query, unsupported


def _legacy(line, old, new):
    for name in (old, new):
        yield query(line, "specified", name, [old + ":inherit"], "inherit")
    yield query(line, "text", old, [old + ":inherit"], new + ": inherit;")
    yield query(line, "specified", new, [old + ":var(--v)"], "var(--v)")
    yield query(line, "specified", old, [new + ":var(--w)"], "var(--w)")
    yield query(line, "is_longhand", old, [old + ":inherit"], "false")


def _standard(call, context):
    line, helper, args, error = call
    if error:
        raise ValueError(error)
    if helper == "test_is_legacy_name_alias":
        yield from _legacy(line, *args)
        return
    if helper == "test_flex_from_longhands":
        style, specified, computed = args
        yield query(line, "specified", "flex", [declaration(style)], specified)
        yield query(line, "computed", "flex", [declaration(style)], computed)
        return
    prop, value, *extra = args
    if len(extra) > 1:
        raise ValueError("unrecognized helper options")
    source = [prop + ":" + value]
    if helper == "test_shorthand_value":
        longhands, = extra
        for key, expected in sorted(longhands.items()):
            yield query(line, "roundtrip", key, source, expected, context)
        yield query(line, "longhands", prop, source, " ".join(sorted(longhands)), context)
    elif helper == "test_invalid_value" and not extra:
        yield query(line, "invalid", prop, source, None, context)
    elif helper in ("test_valid_value", "test_computed_value"):
        op = "roundtrip" if helper == "test_valid_value" else "computed_roundtrip"
        yield query(line, op, prop, source, extra[0] if extra else value, context)
    else:
        raise ValueError(f"unrecognized CSS helper: {helper}")


def _inline(source, first):
    # Only a simple sequence of declarations and readbacks is accepted.
    rules = []
    for line, text in enumerate(source.splitlines(), first):
        statement = text.strip()
        if not statement or statement.startswith("test(() => {") or statement.startswith("}, "):
            continue
        set_ = re.fullmatch(r'target\.style\.(\w+) = "([^"]*)";', statement)
        get = re.fullmatch(r'assert_equals\((target\.style|getComputedStyle\(target\))\.(\w+), '
                           r'"([^"]*)"(?:, "[^"]*")?\);', statement)
        if not (set_ or get):
            yield unsupported(line, "unrecognized inline CSSOM statement")
            continue
        prop = re.sub("[A-Z]", lambda m: "-" + m[0].lower(), (set_[1] if set_ else get[2]))
        if set_:
            if prop == "css-text" and not set_[2]:
                rules.clear()
            else:
                rules.append(prop + ":" + set_[2])
        else:
            op = "computed" if get[1].startswith("getComputedStyle") else "specified"
            yield query(line, op, prop, [";".join(rules)], get[3])


def parsing(fixture, line, source):
    if "function test_flex_from_longhands(" in source:
        if not all(key in source for key in ("Object.entries(longhands)",
                "target.style.setProperty(property, value);",
                "assert_equals(target.style.flex, expectedSpecified,",
                "assert_equals(getComputedStyle(target).flex, expectedComputed,")):
            raise ValueError("unsupported longhand serialization helper")
        split = source.index("\ntest(() => {")
        yield from _inline(source[split:], line + source[:split].count("\n"))
        source = source[:split]
    for call in Literals(source, line).calls():
        try:
            yield from _standard(call, fixture.context())
        except (TypeError, ValueError, AttributeError, KeyError, IndexError) as error:
            yield unsupported(call.line, f"{call.name}: {error}")
