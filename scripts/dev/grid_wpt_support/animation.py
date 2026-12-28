"""Translate CSS Grid WPT animation assertions to native computed-value checks.

This reads literals, not a JS runtime. A sample represents the animation
value, not each browser API the WPT helper uses to obtain that value.
"""
from functools import lru_cache
import math
from pathlib import Path
import re

from .animation_neutral import neutral_samples
from .parsing_cases import case, unsupported
from .parsing_fixtures import Fixture
from .parsing_literals import Literals


@lru_cache(maxsize=4)
def _flip_points(path):
    # Read the pinned helper's actual probes; do not substitute a locally
    # chosen progress list or count repetitions across the browser APIs.
    source = path.read_text(encoding="utf-8")
    match = re.search(r"function\s+expectFlip\s*\([^)]*\)\s*\{\s*return\s*(\[[^]]+])"
                      r"\s*\.map\(", source)
    if not match:
        raise ValueError("unrecognized WPT expectFlip samples")
    return Literals(match[1], 1).value(0)


def _number(value):
    if not isinstance(value, (int, float)) or not math.isfinite(value):
        raise ValueError("expected finite animation progress")
    return float(value)


def _endpoint(options, name):
    keys = [key for key in ("add" + name, "replace" + name) if key in options]
    if len(keys) != 1:
        raise ValueError("unsupported composition endpoint")
    return options[keys[0]], keys[0].startswith("add")


def _initial(prop):
    if prop == "grid-auto-flow":
        return "row"
    if prop.startswith("grid-template-"):
        return "none"
    if prop.startswith(("grid-auto-", "grid-row-", "grid-column-")):
        return "auto"
    raise ValueError("unknown initial property value")


def _helper(fixture, line, name, args):
    opts, *extra = args
    if not isinstance(opts, dict) or not all(isinstance(v, str) for v in opts.values()):
        raise ValueError("expected literal keyframe options")
    prop = opts["property"]

    def resolve(value):
        if value == "inherit":
            value = fixture.rules[".parent"][prop]
        return value

    fields = {}
    if name == "test_composition":
        start, add_from = _endpoint(opts, "From")
        end, add_to = _endpoint(opts, "To")
        if opts.keys() - {"property", "underlying", "addFrom", "replaceFrom", "addTo", "replaceTo"}:
            raise ValueError("unrecognized composition options")
        underlying = resolve(opts.get("underlying", "initial"))
        fields.update(underlying=f"{prop}:{underlying}", add_from=add_from, add_to=add_to)
    else:
        if opts.keys() != {"property", "from", "to"}:
            raise ValueError("unrecognized interpolation options")
        start, end = opts["from"], opts["to"]
    start, end = resolve(start), resolve(end)
    if name == "test_no_interpolation" and not extra:
        folder = fixture.path.parents[1]
        if folder.name == "grid-lanes":
            folder = folder.parent
        path = folder.parent / "support/interpolation-testcommon.js"
        # CSS Animations/Web Animations switch at 0.5. A transition not
        # allowing discrete animation has different scheduling semantics.
        samples = [dict(at=p, expect=start if _number(p) < 0.5 else end)
                   for p in _flip_points(path)]
    elif name in {"test_interpolation", "test_composition"} and len(extra) == 1:
        samples = extra[0]
    else:
        raise ValueError("unsupported animation helper arguments")
    if not isinstance(samples, list) or not samples:
        raise ValueError("missing animation expectations")
    result = []
    for item in samples:
        if not isinstance(item, dict) or item.keys() != {"at", "expect"}:
            raise ValueError("unsupported animation expectation")
        expected = resolve(item["expect"])
        if expected == "initial":
            expected = _initial(prop)
        result.append(case(line, "animation", f"{prop}:{start}", prop, expected,
                           to=f"{prop}:{end}", progress=_number(item["at"]),
                           context=fixture.context(), **fields))
    return result


def cases(path: Path) -> list[dict]:
    fixture = Fixture(path)
    result = []
    for line, source in fixture.scripts:
        script = Literals(source, line)
        while script.pos < len(script.tokens):
            line = script.lines[script.pos]
            try:
                name = script.pop()
                if name in ("'use strict'", '"use strict"', ";"):
                    continue
                if name == "test":
                    result.extend(neutral_samples(script, fixture))
                    continue
                if name not in ("test_interpolation", "test_no_interpolation", "test_composition"):
                    raise ValueError("animation script requires a browser or unsupported control flow")
                if not script.take("("):
                    raise ValueError("expected an animation helper call")
                result.extend(_helper(fixture, line, name, script.sequence(")")))
            except (ValueError, KeyError, OSError, OverflowError) as error:
                result.append(unsupported(line, str(error)))
                break
    if path.parents[1].name == "grid-lanes":
        for sample in result:
            sample.setdefault("context", {})["grid_profile"] = 1
    return result or [unsupported(1, "no animation assertions")]
