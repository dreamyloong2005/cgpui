"""Run pinned, literal WPT scripts against recorded native CSSOM accessors."""
from collections import defaultdict
from hashlib import sha256
import json

from . import wpt_replay
from .parsing_fixtures import Fixture
from .parsing_literals import Literals

HELPERS = {
    "parsing": "ac482e1e1908e9b98f8f1c4b2c457ec77ae5ad2baa074205c4b0f7812f4024b5",
    "computed": "20bd767e8a8bd9e4857a29aecfd52cad305ed4af1cf73a5064916a8a1d38ab01",
    "shorthand": "fa4fcb5e79cb6d1ea9bacc5d3ca11c7b80b52f4049f7f3c201ca5a1f690aea67",
}
CALLS = ("test_valid_value", "test_invalid_value", "test_computed_value", "test_shorthand_value")
# Digest of the 64 reviewed inline scripts, including relative filenames.
# Never load a new script merely because it contains a familiar helper call.
CORPUS = "1fa053ddf89757bed48e19a83cb6129428b891a95e7170f7a1864e5bb42c16a0"


def _literal_program(code):
    tokens = Literals(code, 1)
    if not tokens.tokens or tokens.tokens[0] not in CALLS:
        return False
    while tokens.pos < len(tokens.tokens):
        if tokens.pop() not in CALLS or not tokens.take("("):
            raise ValueError("non-literal CSSOM program")
        tokens.sequence(")")
        tokens.take(";")
    return True


def _sources(grid):
    sources = {}
    for folder, pattern in (("parsing", "*.html"), ("subgrid", "grid-template-*.html"),
                            ("grid-lanes/tentative/parsing", "*.html"),
                            ("grid-lanes/tentative/parsing/grid-subgridded-to-grid-lanes", "*.html"),
                            ("grid-lanes", "grid-lanes-grid-template-columns-computed-withcontent.html")):
        for path in (grid / folder).glob(pattern):
            scripts = Fixture(path).scripts
            if len(scripts) == 1 and _literal_program(scripts[0][1]):
                sources[path.relative_to(grid).as_posix()] = scripts[0][1]
    if sha256(json.dumps(sources, sort_keys=True).encode()).hexdigest() != CORPUS:
        raise ValueError("untrusted or incomplete set of inline WPT CSSOM scripts")
    return sources


def _program(grid, names):
    helpers = []
    for name, digest in HELPERS.items():
        raw = (grid.parent / "support" / (name + "-testcommon.js")).read_bytes()
        if sha256(raw).hexdigest() != digest:
            raise ValueError("untrusted WPT CSSOM helper: " + name)
        helpers.append(raw.decode())
    args = "{" + ",".join(CALLS) + "}"
    sources = _sources(grid)
    programs = ["(" + args + ")=>{\n" + sources[name] + "\n}" for name in names]
    # Lexically scope the helpers to a closed CSSOM facade. No browser
    # object or style value is available to the accessors under test.
    return ("function helpers(document,getComputedStyle,CSS,test){\n" +
            "\n".join(helpers) + "\nreturn " + args + ";\n}\n" +
            "const programs = [" + ",\n".join(programs) + "];")


def _row(case):
    setter, _, value = case["declarations"].partition(":")
    parts = case["cssom_trace"].split("\x1e")
    support = {"missing": None, "0": False, "1": True}
    if (len(parts) != 3 or parts[0] not in support or not value or not setter
            or case["cssom_helper"] not in CALLS or (parts[0] != "1" and any(parts[1:]))):
        raise ValueError("malformed CSSOM trace")
    return [setter, value, case["property"], case["kind"], support[parts[0]], *parts[1:]]


def reconcile(cases, result):
    failures = wpt_replay.verified_failures(len(cases), result)
    for i, case in enumerate(cases):
        case["cssom_replay"] = "failed" if i in failures else "passed"
        if i in failures:
            case["cssom_message"] = failures[i]
        if case["cssom_replay"] != case["status"]:
            case.update(error="upstream CSSOM and native comparison disagree", status="failed")


def verify(grid, checks, browser):
    groups = defaultdict(list)
    for c in checks:
        if "cssom_helper" in c:
            groups[c["file"]].append(c)
    active = {}
    for name, cases in groups.items():
        if browser is None or any("cssom_trace" not in c for c in cases):
            for c in cases:
                if c["status"] == "passed":
                    c.update(status="unsupported", reason="needs complete native CSSOM replay and Chromium")
        else:
            active[name] = cases
    if not active:
        return
    rows = [[name, [_row(c) for c in cases]] for name, cases in active.items()]
    scripts = [wpt_replay._script(grid.parents[1] / "resources", "testharness.js"),
               _program(grid, active)]
    host = wpt_replay.document(scripts, rows, "cssom_host.js")
    result = wpt_replay.execute(host, browser)
    reconcile([c for cases in active.values() for c in cases], result)
