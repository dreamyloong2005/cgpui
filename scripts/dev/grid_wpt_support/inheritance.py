"""Replay WPT inheritance tests using native parent/child computed styles."""
from hashlib import sha256

from . import wpt_replay
from .parsing_fixtures import Fixture
from .parsing_literals import Literals

FIXTURE = "2ce7b7518f9a5570dd920e65f234a5955c875390d66ff6ff00d22f170fb99804"
HELPER = "d7bd7077f9da8cd143ef12883ad41ad7e5b66117fd04ad10c04e5de2356b5485"


def _source(path):
    if sha256(path.read_bytes()).hexdigest() != FIXTURE:
        raise ValueError("untrusted WPT inheritance script")
    [(line, code)] = Fixture(path).scripts
    return line, code


def cases(path):
    first_line, code = _source(path)
    script = Literals(code, first_line)
    results = []
    while script.pos < len(script.tokens):
        line = script.lines[script.pos]
        if not (script.take("assert_not_inherited") and script.take("(")):
            raise ValueError("unexpected inheritance call")
        prop, initial, other = script.sequence(")")
        if not script.take(";"):
            raise ValueError("unterminated inheritance call")
        # Query the exact styles read by assert_initial and assert_not_inherited.
        # The expected strings are never passed to the assertion host.
        for node, parent, child, expected in (
                ("target", "", "initial", initial),
                ("container", "initial", "unset", initial),
                ("target", "initial", "unset", initial),
                ("container", other, "unset", other),
                ("target", other, "unset", initial),
                ("target", other, "inherit", other)):
            results.append(dict(line=line, kind="inheritance", property=prop, node=node,
                                underlying=f"{prop}:{parent}" if parent and node == "target" else "",
                                declarations=f"{prop}:{child if node == 'target' else parent}",
                                expected=[expected]))
    return results


def page(grid, cases):
    raw = (grid.parent / "support/inheritance-testcommon.js").read_bytes()
    if sha256(raw).hexdigest() != HELPER:
        raise ValueError("untrusted WPT inheritance helper")
    _, code = _source(grid / "inheritance.html")
    program = ("function run(document, getComputedStyle, test) {\nconst window = {};\n"
               + raw.decode() + "\nconst {assert_not_inherited} = window;\n" + code + "\n}")
    rows = [[c["property"], c["node"], c["underlying"], c["declarations"], c["actual"]]
            for c in cases]
    helper = wpt_replay._script(grid.parents[1] / "resources", "testharness.js")
    return wpt_replay.document([helper, program], rows, "inheritance_host.js")


def verify(grid, checks, browser):
    probes = [c for c in checks if c["kind"] == "inheritance"]
    if not probes:
        return
    if not browser or any("actual" not in c for c in probes):
        for c in probes:
            if c["status"] == "passed":
                c.update(status="unsupported", reason="needs native inheritance trace and Chromium")
        return
    result = wpt_replay.execute(page(grid, probes), browser)
    if len(probes) % 6 or not isinstance(result, dict) or result.get("rows") != len(probes):
        raise ValueError("incomplete WPT inheritance trace")
    failures = wpt_replay.verified_failures(len(probes) // 3, result)
    for i in range(len(probes) // 3):
        start = 6 * (i // 2)
        group = probes[start + 1:start + 6] if i % 2 else [probes[start]]
        group[0]["cssom_replay"] = "failed" if i in failures else "passed"
        if i in failures:
            group[0].update(status="failed", cssom_message=failures[i])
