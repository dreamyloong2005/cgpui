"""Sample the native animation value at the original WPT keyframe fractions."""
from functools import lru_cache
import math
import re

from grid_wpt_support.parsing_literals import Literals
from .css_records import declaration, query


@lru_cache(maxsize=4)
def _flip_times(path):
    source = path.read_text(encoding="utf-8")
    times, = re.findall(r"function expectFlip\([^)]*\)\s*{\s*return (\[[^]]+])\.map\(", source)
    return Literals(times, 1).value(0)


def _format(expected, prop):
    if expected in ("initial", "unset"):
        return {"flex-basis": "auto", "flex-direction": "row", "flex-wrap": "nowrap"}[prop]
    # WPT compares the sampled value to the computed value of the written
    # expectation. Canonical CSS math places percentages before dimensions.
    if expected.startswith("calc("):
        px, percent = re.fullmatch(r"calc\((-?[\d.]+)px \+ ([\d.]+)%\)", expected).groups()
        return f"calc({percent}% {'-' if px.startswith('-') else '+'} {px.lstrip('-')}px)"
    return expected


def _frames(options):
    result = []
    for side in ("From", "To"):
        key, = [k for k in ("add" + side, "replace" + side) if k in options]
        result.extend([options.pop(key), "1" if key.startswith("add") else "0"])
    return result


def _samples(fixture, call):
    line, helper, args, error = call
    if error:
        raise ValueError(error)
    options, *extra = args
    prop = options.pop("property")
    parent = declaration(fixture.rules.get(".parent", {}))
    underlying = fixture.rules.get(".target", {}).get(prop, "initial")
    if helper == "test_composition":
        underlying = options.pop("underlying", "initial")
        start, add_a, end, add_b = _frames(options)
        samples, = extra
    else:
        start, end = options.pop("from"), options.pop("to")
        add_a = add_b = "0"
        if helper == "test_no_interpolation" and not extra:
            times = _flip_times(fixture.path.parents[2] / "support/interpolation-testcommon.js")
            samples = [dict(at=t, expect=start if t < .5 else end) for t in times]
        elif helper == "test_interpolation":
            samples, = extra
        else:
            raise ValueError("unexpected animation helper")
    if options or not samples:
        raise ValueError("missing samples or unrecognized animation options")
    for sample in samples:
        t = sample["at"]
        if not math.isfinite(t) or set(sample) != {"at", "expect"}:
            raise ValueError("unexpected animation sample")
        inputs = [start, end, underlying, parent, add_a, add_b, str(t)]
        yield query(line, "animate", prop, inputs, _format(sample["expect"], prop), label=f"at {t}")


def animation(fixture, line, source):
    if "target.animate(" in source:
        match = re.search(r"target\.animate\(\{ flexBasis: \['([^']+)', '([^']+)'\] },\s*"
                          r"\{ duration: 1000 }\);", source)
        if not match or "anim.ready.then" not in source or "assert_" in source:
            raise ValueError("unrecognized animation crash program")
        yield query(line, "sample", "flex-basis", [*match.groups(), "initial", "", "0", "0", ".5"],
                    "no-crash")
        return
    # An empty keyframe is the public native neutral endpoint.
    source = re.sub(r"\bfrom:\s*neutralKeyframe\b", "from: ''", source)
    for call in Literals(source, line).calls():
        yield from _samples(fixture, call)
