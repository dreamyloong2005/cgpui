"""Compare CGPUI outputs to the source expectations, not browser layout."""
from decimal import Decimal, ROUND_HALF_UP
import re

from . import protocol


def animation_value(value):
    # css/support/interpolation-testcommon.js normalizes decimal components
    # using Number.toFixed(2) before comparing the two computed values.
    def decimal(match):
        d = Decimal.from_float(float(match[0])).quantize(Decimal(".01"), rounding=ROUND_HALF_UP)
        return "0" if not d else format(d, "f").rstrip("0").rstrip(".")
    # Normalize the two spellings present in the pinned expectations
    # independently. Never accept a result only because CGPUI produced
    # the same serialization error on both the actual and reference.
    def linear(match):
        pixels, sign, percent = match.groups()
        amount = Decimal(percent) * (-1 if sign == "-" else 1)
        op = "-" if pixels.startswith("-") else "+"
        return f"calc({amount:f}% {op} {pixels.lstrip('-')}px)"
    value = re.sub(r"calc\((-?[\d.]+)px\s*([+-])\s*(-?[\d.]+)%\)", linear, value)
    value = re.sub(r"\[\s+", "[", re.sub(r"\s+\]", "]", value))
    return re.sub(r"-?\d*\.\d+(e-?\d+)?", decimal, value)


def compare(case, answer, references):
    status, value = answer
    if status != "ok":
        return {"status": "failed", "error": value}
    expected = case["expected"]
    result = {"actual": value}
    kind = case["kind"]
    if kind == "animation":
        if not expected or len(references) != len(expected) or any(s != "ok" or not v for s, v in references):
            return {"status": "failed", "error": f"bad animation reference: {references}"}
        result["computed_expected"] = [v for s, v in references]
        passed = bool(value) and any(
            animation_value(value) == animation_value(v) == animation_value(raw)
            for (_, v), raw in zip(references, expected, strict=True))
    elif kind == "resolved" and case.get("property") == "rect-ratio" and "lane_read" in case:
        from .lanes_getters import compare_ratio
        return compare_ratio(case, value)
    elif kind == "geometry":
        from .geometry import compare_bounds
        if case.get("property") == "list-viewport" and "reference_case" in case:
            from .lanes_list import resolve_reference
            try:
                resolve_reference(case, references)
            except ValueError as error:
                return {"status": "failed", "error": str(error)}
        return compare_bounds(case, value)
    elif kind == "relayout" and case.get("property") == "native-text":
        from .relayout_text import compare_heights
        return compare_heights(case, value)
    elif kind == "relayout" and case.get("property") == "lane-scroll":
        from .lanes_scroll import trace
        return trace(case, value)
    elif kind == "reftest":
        from .reftest import compare
        return compare(case, value, references)
    elif kind == "contains":
        passed = bool(expected) and all(fragment in value for fragment in expected)
    elif kind in ("valid", "invalid"):
        passed = not expected or value in expected
    else:
        passed = value in expected
    return dict(result, status="passed" if passed else "failed")


def evaluate(cases):
    work = [case for case in cases if case["kind"] != "unsupported"]
    queries = list(work)
    refs = []
    cssom = {}
    for case in work:
        if "cssom_helper" in case:
            cssom[len(refs)] = len(queries)
            queries.append(dict(case, kind="cssom", underlying=case["kind"]))
        start = len(queries)
        if case["kind"] in ("reftest", "geometry") and "reference_case" in case:
            queries.append(case["reference_case"])
        if case["kind"] == "animation":
            prop = case["property"]
            for value in case["expected"]:
                queries.append(dict(kind="computed", property=prop, declarations=f"{prop}:{value}",
                                    context=case.get("context", {})))
        refs.append(slice(start, len(queries)))
    answers = protocol.run(queries)
    for i, case in enumerate(work):
        case.update(compare(case, answers[i], answers[refs[i]]))
        if answers[i][0] != "ok" or any(status != "ok" for status, _ in answers[refs[i]]):
            case.update(status="failed", native_error=True)
        if i in cssom:
            status, value = answers[cssom[i]]
            if status == "ok":
                case["cssom_trace"] = value
            else:
                case.update(status="failed", native_error=True, error="native CSSOM trace: " + value)
