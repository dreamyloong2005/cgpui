"""Replay the upstream WPT assertions against CGPUI's native metric stream.

The two unmodified WPT scripts have pinned SHA256 digests. Fixture scripts,
the native pass/fail decisions and the Chromium layout tree never enter the
assertion host. Each authored attribute becomes one independently checked
test so that an early assertion failure cannot hide a second mismatch.
"""
from hashlib import sha256
import html
import json
from pathlib import Path
import re
import subprocess
import tempfile

from . import layout_relations
from .corpus import CACHE
from .measurements import METRICS, SCROLL

SCRIPTS = {
    "testharness.js": "7a108d7cfa98ac413ddb38f82fd509fb2037dfcc25ccf466567520cbb6bdf1fa",
    "check-layout-th.js": "b15666105c99548df947b3b9182e78cbadc2871e53f51e26c7c7aa27cf0bef1c",
}


def _script(folder, name):
    data = (folder / name).read_bytes()
    if sha256(data).hexdigest() != SCRIPTS[name] or b"</script" in data.lower():
        raise ValueError(f"untrusted WPT assertion helper: {name}")
    return data.decode("utf-8")


def document(scripts, rows, host):
    host = Path(__file__).with_name(host).read_text(encoding="utf-8")
    data = json.dumps(rows, ensure_ascii=True, allow_nan=False, separators=(",", ":"))
    scripts = [*scripts, "const nativeRows=" + data.replace("<", "\\u003c") + ";\n" + host]
    if any("</script" in s.lower() for s in scripts):
        raise ValueError("unsafe script end tag")
    return ('<!doctype html><meta charset=utf-8><meta http-equiv="Content-Security-Policy" '
            'content="default-src \'none\';script-src \'nonce-check\'"><body>' +
            "".join('<script nonce="check">' + s + '\n</script>' for s in scripts))


def page(grid, rows):
    helpers = grid.parents[1] / "resources"
    return document([_script(helpers, name) for name in SCRIPTS], rows, "check_layout_host.js")


def execute(source_html, browser):
    CACHE.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=CACHE, prefix="assertions-") as tmp:
        folder = Path(tmp)
        source = folder / "assertions.html"
        source.write_bytes(source_html.encode())
        proc = subprocess.run([str(browser.resolve()), "--headless", "--no-first-run",
                               "--disable-extensions", "--disable-background-networking",
                               f"--user-data-dir={folder / 'profile'}", "--dump-dom", source.as_uri()],
                              capture_output=True, check=True, timeout=120)
        body = re.search(rb"<body>(.*?)</body>", proc.stdout, re.S)
        if not body or not body[1].startswith(b"{"):
            raise ValueError("WPT assertion host did not complete")
        return json.loads(html.unescape(body[1].decode()))


def _rows(cases):
    for case in cases:
        checks = []
        for check in case["checks"]:
            if check.get("mode") in ("offset-relation", "rect-baseline"):
                checks.append(layout_relations.replay(check, len(case["actual"]) // 4))
                continue
            attribute = check["attribute"]
            if (attribute not in METRICS or METRICS[attribute] != check["key"]
                    or not isinstance(check["authored"], str) or not check["authored"]):
                raise ValueError("invalid checkLayout attribute")
            for index in (check["index"], check.get("relative_to", 0)):
                if type(index) is not int or not 0 <= index < len(case["actual"]) // 4:
                    raise ValueError("invalid checkLayout index")
            if check["key"] in SCROLL and len(case.get("scroll_size", [])) != 2:
                raise ValueError("missing native scroll size")
            checks.append([check["index"], attribute, check["authored"],
                           check.get("relative_to"), check.get("adjust", 0)])
            if attribute.startswith("data-total-"):
                checks[-1].append(check["client"])
        if not checks:
            raise ValueError("no checkLayout attributes")
        yield [case["actual"], case["used_edges"], checks, case.get("scroll_size")]


def verified_failures(total, result):
    if (not total or not isinstance(result, dict) or not isinstance(result.get("failures"), list)
            or any(type(result.get(key)) is not int or result[key] != wanted
                   for key, wanted in (("status", 0), ("count", total), ("read", total)))):
        raise ValueError(f"incomplete WPT replay, expected {total}: {str(result)[:240]}")
    failures = {}
    for record in result["failures"]:
        if not isinstance(record, list) or len(record) != 2:
            raise ValueError("invalid assertion failure record")
        index, message = record
        if (type(index) is not int or not 0 <= index < total or index in failures
                or not isinstance(message, str) or not message):
            raise ValueError("invalid assertion failure record")
        failures[index] = message
    return failures


def reconcile(cases, result):
    failures = verified_failures(sum(len(c["checks"]) for c in cases), result)
    index = 0
    for case in cases:
        failed = {d["ordinal"] for d in case["differences"]}
        outcomes = case["check_layout"] = []
        for ordinal, check in enumerate(case["checks"]):
            missed = index in failures
            outcomes.append("failed" if missed else "passed")
            if missed:
                case.setdefault("wpt_messages", []).append([ordinal, failures[index]])
            if missed != (ordinal in failed):
                case["status"] = "failed"
                case.setdefault("replay_disagreement", []).append(ordinal)
                case["error"] = "upstream checkLayout and native comparison disagree"
            index += 1


def verify(grid, files, checks, browser):
    cases = []
    for case in checks:
        if case["kind"] != "geometry":
            continue
        if files[case["file"]]["type"] != "geometry" and not case.get("testharness_replay"):
            continue
        if "differences" in case:
            cases.append(case)
        elif case["status"] == "passed":
            raise ValueError("missing comparison for checkLayout replay")
    if not cases:
        return
    if browser is None:
        for case in cases:
            if case["status"] == "passed":
                case.update(status="unsupported", reason="needs Chromium for checkLayout replay")
        return
    rows = list(_rows(cases))
    reconcile(cases, execute(page(grid, rows), browser))
