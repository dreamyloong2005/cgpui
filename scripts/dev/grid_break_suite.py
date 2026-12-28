"""Run the independent CSS Break Grid supplements serially; not part of CSS Grid acceptance."""
import argparse
from importlib import import_module
import json
from pathlib import Path
import re
import subprocess
import sys

import grid_break_wpt as common

ITEM = "grid-item-fragmentation-{:03}.html"
CONTAINER = "grid-container-fragmentation-{:03}.html"
OOF = "grid-item-oof-{:03}.html"
# Explicit allowlist. IDs are local to each adapter; only paths and
# digests are unique across the suite. Mixed adapters expose FILES.
REGISTRY = {
    "grid_break_wpt": (21, ITEM),
    "grid_avoid_break_wpt": (4, ITEM),
    "grid_baseline_break_wpt": (1, ITEM),
    "grid_clip_break_wpt": (5, CONTAINER),
    "grid_coincident_break_wpt": (2, "grid-item-{:03}.html"),
    "grid_column_break_wpt": (2, None),
    "grid_container_break_wpt": (7, CONTAINER),
    "grid_descendant_break_wpt": (5, OOF),
    "grid_host_break_wpt": (1, CONTAINER),
    "grid_line_break_wpt": (12, ITEM),
    "grid_margin_break_wpt": (1, "grid-item-fragmentation-{:03}.tentative.html"),
    "grid_nested_break_wpt": (2, ITEM),
    "grid_parallel_break_wpt": (2, None),
    "grid_positioned_break_wpt": (9, OOF),
    "grid_rigid_break_wpt": (3, ITEM),
    "grid_wrap_break_wpt": (2, ITEM),
}
EXPECTED = 79


def inventory(name):
    count, pattern = REGISTRY[name]
    module = import_module(name)
    if len(module.PIN) != count or (not pattern and module.FILES.keys() != module.PIN.keys()):
        raise ValueError(f"expected {count} pinned fixtures")
    pins = {}
    for n, digest in module.PIN.items():
        if type(n) is not int or n < 0 or not re.fullmatch("[0-9a-f]{64}", digest):
            raise ValueError(f"invalid fixture pin: {n}")
        file = pattern.format(n) if pattern else module.FILES[n]
        pins[n] = dict(source="css/css-break/grid/" + file, sha256=digest, tentative=".tentative." in file)
    return pins


def check(report, result):
    if not isinstance(report, dict):
        raise ValueError("expected CSS Break report object")
    if isinstance(report.get("cases"), list):
        result["cases"] = report["cases"]
    if report.get("revision") != common.corpus.REV or report.get("supplemental") is not True:
        raise ValueError("wrong WPT revision or missing supplemental flag")
    rows = common.index(result["cases"], result["pins"])
    for n, row in rows.items():
        if row.get("tentative", False) is not result["pins"][n]["tentative"]:
            raise ValueError(f"wrong tentative marker: {n}")
    clean = sum(type(r.get("differing_pixels")) is int and r["differing_pixels"] == 0 and "error" not in r
                for r in rows.values())
    if clean != result["expected"]:
        result["passed_cases"] = clean
        raise ValueError(f"{len(rows) - clean} failing or unverified cases")
    if result["returncode"] != 0 or report.get("passed") is not True or "error" in report:
        raise ValueError("adapter failed despite clean case rows")
    result.update(passed=True, passed_cases=clean)


def run(name, args):
    result = dict(expected=REGISTRY[name][0], passed=False, passed_cases=0, returncode=None, pins={}, cases=[])
    stdout = stderr = ""
    try:
        result["pins"] = inventory(name)
        # Reuse the pinned CLI and its existing native driver. A child
        # process captures build-tool diagnostics even on Windows.
        command = [sys.executable, "-B", str(Path(__file__).with_name(name + ".py")), *args]
        child = subprocess.run(command, capture_output=True, encoding="utf-8", errors="replace")
        stdout, stderr = child.stdout, child.stderr
        result["returncode"] = child.returncode
        report = json.loads(stdout)
        json.dumps(report, allow_nan=False)
        check(report, result)
    except (ImportError, OSError, ValueError, TypeError, AttributeError, SyntaxError) as error:
        result.update(error=str(error), stdout=stdout, stderr=stderr)
    return result


def collect(args):
    modules, tentative = {}, {}
    for name in REGISTRY:
        print(f"CSS Break: {name}", file=sys.stderr, flush=True)
        modules[name] = run(name, args)
        ids = [n for n, p in modules[name]["pins"].items() if p["tentative"]]
        if ids:
            tentative[name] = ids
    pins = [pin for result in modules.values() for pin in result["pins"].values()]
    counts = dict(modules=len(modules), expected=EXPECTED, reported=sum(len(m["cases"]) for m in modules.values()),
                  passed=sum(m["passed_cases"] for m in modules.values()), tentative=sum(map(len, tentative.values())))
    errors = []
    if set(REGISTRY) != {p.stem for p in Path(__file__).parent.glob("grid*break_wpt.py")}:
        errors.append("CSS Break script inventory differs from registry")
    if len(pins) != EXPECTED or any(len({pin[key] for pin in pins}) != EXPECTED for key in ("source", "sha256")):
        errors.append(f"expected {EXPECTED} distinct pinned sources and digests")
    if tentative != {"grid_margin_break_wpt": [27]}:
        errors.append("unexpected tentative inventory")
    passed = not errors and all(m["passed"] for m in modules.values())
    return dict(schema_version=1, revision=common.corpus.REV, supplemental=True, passed=passed,
                counts=counts, tentative=tentative, modules=modules, errors=errors)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--wpt-root", type=Path, help="use only the local WPT tree")
    parser.add_argument("--fixtures", type=Path, help="override the local css/css-break/grid directory")
    opts = parser.parse_args()
    args = []
    if opts.wpt_root:
        args.extend(["--wpt-root", str(opts.wpt_root)])
    if opts.fixtures:
        args.extend(["--fixtures", str(opts.fixtures)])
    report = collect(args)
    print(json.dumps(report, indent=2, allow_nan=False))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
