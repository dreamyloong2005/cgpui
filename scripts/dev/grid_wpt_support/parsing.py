"""Static adapters for css/css-grid/parsing WPT inputs and expectations.

Each record is a native assertion, not a claim that WPT's DOM test ran.
Preserve source line numbers and explicit unsupported records for audit.
"""

from pathlib import Path
import re

from .parsing_cases import case, shorthand, standard, tracks, unsupported
from .parsing_fixtures import Fixture, declarations
from .parsing_legacy import legacy
from .parsing_literals import Literals, unquote

_REPEAT_STRESS = re.compile(
    r"let\s+value\s*=\s*'';\s*"
    r"for\s*\(let\s+i\s*=\s*0;\s*i\s*<\s*(\d{1,6});\s*\+\+i\)\s*\{\s*"
    r"value\s*\+=\s*\x60( repeat\(1000, \$\{i\}px\))\x60;\s*\}\s*"
    r"document\.body\.style\.gridTemplateColumns\s*=\s*value;\s*"
    r"document\.body\.textContent\s*=\s*'PASS';")


def _translate(fixture, source, call):
    if call.error:
        raise ValueError(call.error)
    if call.name in ("test_valid_value", "test_invalid_value", "test_computed_value",
                     "test_shorthand_value"):
        checks = standard(fixture, call)
        if fixture.path.parent.name == "grid-subgridded-to-grid-lanes":
            _lane_subgrid(fixture, checks)
        return checks
    if call.name in ("test_shorthand_roundtrip", "testValidGridTemplate",
                     "testValidGta", "testInvalidGta"):
        return shorthand(call)
    if call.name in ("grid_template_columns", "grid_template_rows", "runTest"):
        return tracks(fixture, call)
    return legacy(fixture, call, source)


def _lane_subgrid(fixture, checks):
    parent = fixture.ids.get("parent")
    style = fixture.target("parent")
    item = fixture.target()
    rows = "grid-template-rows" in style
    tracks = "grid-template-rows" if rows else "grid-template-columns"
    placement = "grid-row" if rows else "grid-column"
    if (parent is None or fixture.parents.get("target") is not parent or len(parent.children) != 1
            or fixture.ids["target"].children or fixture.ids["target"].text.strip()
            or parent.text.strip() or set(style) != {"display", tracks} or set(item) != {"display", placement}
            or style["display"] != "grid-lanes" or item["display"] != "grid"
            or len(checks) != 1 or checks[0]["kind"] != "resolved"):
        raise ValueError("expected a single empty grid sharing the lanes axis")
    check = checks[0]
    check["context"].update(lane_subgrid=1, lane_rows=rows, template=declarations(style))
    check["children"] = [dict(declarations=declarations(item, (placement,)))]


def _other(fixture, line, source):
    """Stand-alone files with no literal helper calls."""
    stress = _REPEAT_STRESS.fullmatch(source.strip())
    for index, text in enumerate(source.splitlines(), line):
        match = re.fullmatch(
            r"""\s*assert_equals\(getComputedStyle\((\w+)\)\.gridTemplate,\s*"""
            r"""('(?:[^'\\]|\\.)*'|"(?:[^"\\]|\\.)*")\);\s*""", text)
        if match and fixture.target(match[1]):
            yield case(index, "computed", declarations(fixture.target(match[1])),
                       "grid-template", unquote(match[2]))
        elif "document.body.style.gridTemplateColumns" in text:
            if stress and 0 < int(stress[1]) <= 100000:
                yield case(index, "stress", "grid-template-columns:" + stress[2],
                           "grid-template-columns", "no crash",
                           context={"repeat_count": int(stress[1])})
            else:
                yield unsupported(index, "unrecognized dynamic track-list assignment")


def cases(path: Path) -> list[dict]:
    """Extract one file; only consume static literals, never execute JS."""
    if path.name == "grid-template-node-not-connected.html":
        from .parsing_detached import detached
        return [detached(path)]
    fixture = Fixture(path)
    result = []
    for line, source in fixture.scripts:
        calls = list(Literals(source, line).calls())
        if not calls or all(c.name == "inline" for c in calls):
            other = list(_other(fixture, line, source))
            if other:
                result.extend(other)
                continue
        for call in calls:
            if call.name == "inline":
                result.append(unsupported(call.line, "unmatched inline assertion"))
                continue
            try:
                assertions = _translate(fixture, source, call)
            except (ValueError, TypeError, IndexError, KeyError) as error:
                result.append(unsupported(call.line, f"{call.name}: {error}"))
                continue
            target = fixture.target()
            lanes = target.get("display") == "grid-lanes"
            if (lanes or "grid-lanes" in path.parts or
                    (path.name.endswith(".tentative.html") and "intrinsic" in path.name)):
                # Select the draft grammar, not an expected getter value.
                # The native parser distinguishes the two display contexts.
                for assertion in assertions:
                    context = assertion.setdefault("context", {})
                    context["grid_profile"] = 1 if lanes else 2
                    if lanes:
                        context["lane_rows"] = target.get("grid-lanes-direction") == "row"
            if call.name in {"test_valid_value", "test_invalid_value",
                               "test_shorthand_value", "test_computed_value"}:
                # test_valid_value generates a typed grammar check and a
                # single WPT test for set/get/roundtrip. Do not double-count.
                for assertion in assertions:
                    if assertion["kind"] not in ("valid", "unsupported"):
                        assertion["cssom_helper"] = call.name
            result.extend(assertions)
    return result or [unsupported(1, "no recognized static WPT assertions")]
