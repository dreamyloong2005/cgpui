"""Map literal calls to native declaration, serialization and track assertions."""

from .parsing_fixtures import declarations

TRACKS = ("grid-template-columns", "grid-template-rows")
_LONGHANDS = {*TRACKS, "grid-template-areas", "grid-auto-columns", "grid-auto-rows",
              "grid-auto-flow", "grid-column-start", "grid-column-end",
              "grid-row-start", "grid-row-end", "row-gap", "column-gap",
              "grid-lanes-direction", "grid-lanes-pack", "fit-tolerance"}
_PROPERTIES = _LONGHANDS | {"grid", "grid-template", "grid-area", "grid-column",
                            "grid-row", "gap", "grid-gap", "grid-row-gap", "grid-column-gap",
                            "grid-lanes"}


def case(line, kind, declarations="", property="", expected=None, **options):
    if not isinstance(declarations, str) or not isinstance(property, str):
        raise ValueError("expected CSS declaration strings")
    if expected is None:
        expected = []
    elif isinstance(expected, str):
        expected = [expected]
    if not isinstance(expected, list) or not all(isinstance(s, str) for s in expected):
        raise ValueError("expected a string or array of allowed serializations")
    return dict(line=line, kind=kind, declarations=declarations,
                property=property, expected=expected, **options)


def unsupported(line, reason, **options):
    return case(line, "unsupported", reason=reason, **options)


def standard(fixture, call):
    """WPT css/support/{parsing,computed,shorthand}-testcommon.js."""
    line, helper, args, _ = call
    prop, value, *extra = args
    if len(extra) > 1 or not isinstance(prop, str) or not isinstance(value, str):
        raise ValueError(f"unsupported {helper} arguments")
    css = f"{prop}:{value}"
    if prop not in _PROPERTIES:
        return [unsupported(line, "non-Grid property or alias", declarations=css,
                            property=prop)]
    if helper == "test_invalid_value":
        return [case(line, "invalid", css, prop)]
    expected = extra[0] if extra else value
    if helper == "test_valid_value":
        return [case(line, "valid", css, prop),
                case(line, "specified", css, prop, expected, roundtrip=True)]
    if helper == "test_computed_value":
        display = fixture.target().get("display", "") if prop in TRACKS else ""
        layout = any(word in ("grid", "inline-grid", "grid-lanes", "inline-grid-lanes")
                     for word in display.lower().split())
        context = fixture.context()
        if display and not layout:
            # Preserve the fixture separately from the single declaration
            # assigned and cleared by computed-testcommon.js on each read.
            context["declarations"] = "display:" + display
        return [case(line, "resolved" if layout else "computed", css, prop, expected,
                     roundtrip=True, context=context,
                     children=fixture.children() if layout else [])]
    if helper == "test_shorthand_value" and isinstance(expected, dict):
        result = []
        for key, longhand in sorted(expected.items()):
            if key in _LONGHANDS:
                result.append(case(line, "specified", css, key, longhand, roundtrip=True))
            else:
                result.append(unsupported(line, "non-Grid longhand or alias", declarations=css,
                                          property=key, expected=longhand))
        # With the fixture's initially empty style, checking the exact
        # assigned set covers the helper's post-clear length assertion.
        if _LONGHANDS.issuperset(expected):
            result.append(case(line, "longhands", css, prop, " ".join(sorted(expected))))
        else:
            result.append(unsupported(line, "longhand set includes non-Grid properties",
                                      declarations=css, property=prop))
        return result
    raise ValueError(f"unknown helper: {helper}")


def shorthand(call):
    line, helper, args, _ = call
    if helper == "test_shorthand_roundtrip":
        css, properties, *contains = args
        result = []
        for key, value in sorted(properties.items()):
            if key in _PROPERTIES:
                result.append(case(line, "specified", css, key, value, roundtrip=bool(value)))
            else:
                result.append(unsupported(line, "non-Grid property or alias", declarations=css,
                                          property=key, expected=value))
        for part in contains[0] if contains else ():
            result.append(case(line, "contains", css, "cssText", part))
        return result
    if helper == "testValidGridTemplate":
        if len(args) == 4:
            rows, cols, areas, expected = args
            css = declarations({"grid-template-rows": rows, "grid-template-columns": cols,
                                "grid-template-areas": areas})
            return [case(line, "specified", css, "grid-template", expected)]
        template, areas, *result = args
        css = f"grid-template:{template};grid-template-areas:{areas}"
        return [case(line, "specified", css, "grid-template", result[0] if result else template),
                case(line, "specified", css, "grid-template-areas", areas)]
    prop = "grid-template-areas"
    return [case(line, "valid" if helper == "testValidGta" else "invalid",
                 f"{prop}:{args[0]}", prop)]


def tracks(fixture, call):
    line, helper, args, _ = call
    placement = None
    if helper == "runTest":
        axis, value, child, expected = args
        placement = {axis: str(child)}
        prop = TRACKS[0] if axis == "grid-column" else TRACKS[1]
    else:
        prop = helper.replace("_", "-")
        value, expected = args
    return [case(line, "resolved", f"{prop}:{value}", prop, expected,
                 context=fixture.context(), children=fixture.children(placement=placement),
                 roundtrip=helper == "runTest")]
