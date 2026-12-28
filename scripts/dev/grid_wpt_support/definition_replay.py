"""Run the reviewed implicit-track programs on native CSSOM and offset results."""
from collections import defaultdict
from hashlib import sha256
import re

from . import protocol, wpt_replay
from .definition_sources import HELPER, Source
from .parsing_cases import TRACKS

PIN = {
    "grid-template-columns-rows-resolved-values-001.html":
        "a824893cb8e52936f475c4b573218d536782e8b9d3b47dbbbe7436b01676743d",
    "grid-template-columns-rows-resolved-values-001.tentative.html":
        "3df4562157acfb262f59d23d47b9521e3fd2832b0160e4d9ed87851b66caaa54",
    "grid-inline-template-columns-rows-resolved-values-001.html":
        "3cf70baef8a413bce33adf27565a3f90de15dc4cd8f40c0adab17c6c04b1f7a7",
    "grid-inline-template-columns-rows-resolved-values-001.tentative.html":
        "b55a3a888a0e822782c62030c19e43e1939de2f9f05ed4bcf0bf41922828c2fc",
}


def _source(grid, name):
    path = grid / name
    if (name != "grid-definition/" + path.name or
            sha256(path.read_bytes()).hexdigest() != PIN.get(path.name)):
        raise ValueError("unreviewed resolved-value program")
    [(_, code)] = Source(path).scripts
    return "(document,TestingUtils,test,setup,done)=>{\n" + code + "\n}"


def _snapshot(c):
    # Compare only two independently assigned, valid longhands. A clear
    # removes all writes for that longhand, not unrelated declarations.
    # Do not normalize invalid writes or guess at retained CSSOM state.
    if c["kind"] == "resolved":
        return protocol.request(0, c)
    if c["kind"] != "assigned" or c["underlying"] != "resolved":
        raise ValueError("unexpected resolved read")
    latest = {}
    for assignment in c["to"].split("\x1e") if c["to"] else ():
        key, _, value = assignment.partition(":")
        if key not in TRACKS or not re.fullmatch(r"(?:auto|[0-9]+px)(?: (?:auto|[0-9]+px))*", value):
            raise ValueError("unreviewed track write")
        latest[key] = value
    if [latest.get(k, "") for k in TRACKS] != c["track_inputs"][1:]:
        raise ValueError("inconsistent resolved-value assignment history")
    css = ";".join([c["declarations"], *(k + ":" + latest[k] for k in TRACKS if k in latest)])
    return protocol.request(0, dict(c, kind="resolved", declarations=css, to="", underlying=""))


def conflicts(groups):
    # A contradictory expectation never waives a failure. Equivalent
    # assignment histories must also produce identical native CSSOM reads,
    # even if returning different strings would satisfy both programs.
    for name, tentative in groups.items():
        if not name.endswith(".tentative.html"):
            continue
        ordinary = groups.get(name.removesuffix(".tentative.html") + ".html")
        if not ordinary:
            continue
        queries = (c for c in tentative if c["kind"] == "resolved")
        for a, b in zip(ordinary, queries, strict=True):
            if a["track_inputs"] != b["track_inputs"] or _snapshot(a) != _snapshot(b):
                continue
            if "actual" in a and "actual" in b:
                same = a["actual"] == b["actual"]
                b["paired_track_read"] = {"id": a["id"], "consistent": same}
                if not same:
                    b.update(status="failed", error="equivalent track queries returned different native values")
            if set(a["expected"]).isdisjoint(b["expected"]):
                b["conflicts_with"] = {k: a[k] for k in ("file", "line", "id", "expected")}


def _rows(cases, tentative, tests):
    stride = 3 if tentative else 2
    if len(cases) != 38 * stride:
        raise ValueError("incomplete resolved-value source")
    result = []
    for i in range(0, len(cases), stride):
        pair = cases[i:i+2]
        columns, rows = pair
        inputs = columns["track_inputs"]
        if ([c["property"] for c in pair] != list(TRACKS) or
                any(c["track_inputs"] != inputs or c["line"] != columns["line"] for c in cases[i:i+stride]) or
                any(not isinstance(c["actual"], str) for c in pair)):
            raise ValueError("inconsistent track reads")
        tests.append(pair)
        metrics = None
        if tentative:
            layout = cases[i+2]
            metrics = layout["actual"]
            if (layout["kind"] != "geometry" or not isinstance(metrics, list)
                    or len(metrics) != 4 * (1 + layout["child_count"]) or not layout["child_count"]):
                raise ValueError("missing offset trace")
            tests.append([layout])
        result.append([*inputs, columns["actual"], rows["actual"], metrics])
    return result


def reconcile(tests, result):
    failures = wpt_replay.verified_failures(len(tests), result)
    for i, group in enumerate(tests):
        # The upstream test() combines both reads and stops on its
        # first failure. Keep both independent native assertions too.
        first = group[0]
        first["definition_replay"] = "failed" if i in failures else "passed"
        first["definition_check_ids"] = [c["id"] for c in group]
        if i in failures:
            first["definition_message"] = failures[i]
        if (i in failures) != any(c["status"] == "failed" for c in group):
            first.update(status="failed", error="testing-utils and native checks disagree")


def verify(grid, checks, browser):
    groups = defaultdict(list)
    for c in checks:
        if c["file"].removeprefix("grid-definition/") in PIN:
            groups[c["file"]].append(c)
    active, tests, data = [], [], []
    for name, group in groups.items():
        if not browser or any("actual" not in c for c in group):
            for c in group:
                if c["status"] == "passed":
                    c.update(status="unsupported", reason="needs native resolved-value trace and Chromium")
            continue
        active.append(_source(grid, name))
        data.append(_rows(group, name.endswith(".tentative.html"), tests))
    if not active:
        return
    helper = (grid / "grid-definition/support/testing-utils.js").read_bytes()
    if sha256(helper).hexdigest() != HELPER:
        raise ValueError("unreviewed testing-utils.js")
    scripts = [wpt_replay._script(grid.parents[1] / "resources", "testharness.js"),
               "function helpers(document,getComputedStyle,test){\n" + helper.decode() +
               "\nreturn TestingUtils;\n}\nconst programs = [" + ",\n".join(active) + "];"]
    page = wpt_replay.document(scripts, data, "definition_host.js")
    reconcile(tests, wpt_replay.execute(page, browser))
    conflicts({k: g for k, g in groups.items() if all("track_inputs" in c for c in g)})
