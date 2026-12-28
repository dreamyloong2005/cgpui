"""Native counterfactuals for #6057, never a source of WPT exemptions."""
from copy import deepcopy

from . import protocol, reftest_paint


def _variant(row, alignment, ltr=False):
    query = deepcopy(row)
    child = query["children"][2]
    first, rest = child["declarations"].split(";", 1)
    if not first.startswith("align-self:"):
        raise ValueError("unexpected mixed baseline declarations")
    if ltr:
        # The parent is LTR. Clear both the override and the text hint.
        rest = rest.replace(";direction:rtl", "")
        child["rtl_lines"] = False
    child["declarations"] = "align-self:" + alignment + ";" + rest
    return query


def _controls(panel, adjacent):
    # Both sides have the same row bounds. The fourth span starts at
    # the far edge of row one, so LTR self-end abuts that span.
    source, target = panel["actual"], panel["expected_rectangles"]
    for side, row in (("source", panel), ("reference", panel["reference_case"])):
        for direction in ("rtl", "ltr"):
            ltr = direction == "ltr"
            end = source[25][0] - source[18][2] if ltr else source[18][0]
            yield side, direction+"_self_end_x", _variant(row, "self-end", ltr), source, end
            yield side, direction+"_last_baseline_x", _variant(row, "last baseline", ltr), source, target[18][0]

    # On the reference side A/B and M/N already have equal last-baseline
    # distances from the right edge: 1+24 and 1+12+12. Removing either
    # peer leaves a group, removing both leaves R/S at its own self-end.
    # Do not change R/S itself or the reference padding on M/N.
    for key, inactive in (("ab_only_x", (1,)), ("mn_only_x", (0,)), ("neither_x", (0, 1))):
        row = deepcopy(panel["reference_case"])
        for i in inactive:
            child = row["children"][i]
            child["declarations"] = child["declarations"].replace("align-self:last baseline", "align-self:self-end")
        x = source[18][0] if len(inactive) == 2 else target[18][0]
        yield "reference_peers", key, row, source, x

    # The next two passing panels in this same pinned file have a
    # vertical-rl grid and an LTR R/S. Compare just their reference sides.
    if len(adjacent) != 2:
        raise ValueError("missing adjacent baseline controls")
    for offset, other in enumerate(adjacent, 1):
        row, trace = other["reference_case"], other["expected_rectangles"]
        if (other["file"] != panel["file"] or other["reference"] != panel["reference"]
                or other["baseline_index"] != panel["baseline_index"] + offset
                or row["line"] != panel["reference_case"]["line"] + offset
                or other["status"] != "passed" or other["actual"] != trace or len(trace) != 53
                or row["declarations"] != panel["declarations"].replace("vertical-lr", "vertical-rl")
                or row["children"][2]["rtl_lines"]
                or row["children"][2]["declarations"] !=
                "align-self:baseline;justify-self:self-start;writing-mode:horizontal-tb"):
            raise ValueError("unmatched adjacent vertical-rl baseline control")
        label = f"vertical_rl_reference_line_{row['line']}"
        # Last B glyph left + 20% descent of the 30px sideways font.
        yield label, "ltr_last_baseline_x", _variant(row, "last baseline"), trace, trace[10][0]+6
        yield label, "ltr_self_start_x", _variant(row, "self-start"), trace, trace[18][0]


def observe(panel, adjacent):
    """Only for panels exactly matched by mixed_baseline_proof.diagnose."""
    controls = list(_controls(panel, adjacent))
    answers = protocol.run([query for _, _, query, _, _ in controls])
    observations = {}
    for (side, key, _, trace, x), (status, value) in zip(controls, answers, strict=True):
        if status != "ok":
            raise ValueError(f"{side} {key}: {value}")
        actual = reftest_paint.paint(value)
        expected = deepcopy(trace)
        # Four grid borders, two preceding spans of seven commands
        # each. Translate only the fill, four borders and both glyphs.
        delta = x - trace[18][0]
        for command in expected[18:25]:
            command[0] += delta
        if actual != expected:
            raise ValueError(f"{side} {key}: unexpected paint commands")
        observations.setdefault(side, {})[key] = actual[18][0]
    return observations
