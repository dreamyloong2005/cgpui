"""Run native CGPUI Grid assertions adapted from a complete, pinned WPT inventory.

The default gate fails on unadapted tests, unsupported assertions or mismatches.
"""
import argparse
from fnmatch import fnmatchcase
from pathlib import Path

from grid_wpt_support import corpus, evaluate, harness, inventory, report, native_session
from grid_wpt_support import cascade, crashtests, geometry, reftest, wpt_replay
from grid_wpt_support import cssom_replay, inheritance, lanes_scroll, lanes_getters, lanes_viewport
from grid_wpt_support import definition_replay, pinned_manifest, visual_pairs, grid_1_2
from grid_wpt_support.programs import extract

SUITES = ("all", "parsing", "animation", "geometry", "harness", "reftest", "crashtest", "visual")


def selected(name, row, suite, pattern):
    if row["type"] in ("reference", "support") or not fnmatchcase(name, pattern):
        return False
    if suite in ("geometry", "reftest", "crashtest", "visual"):
        return row["type"] == suite
    if suite == "harness":
        return (row["type"] == "testharness" or
                (row["type"] in ("unclassified", "visual") and harness.matches(Path(name))))
    return (suite == "all" or name.startswith(suite + "/") or
            (suite == "parsing" and name.startswith("grid-lanes/tentative/parsing/")) or
            (suite == "animation" and name.startswith("grid-lanes/animation/")))


def collect(grid, files, suite, pattern, browser=None):
    checks = []
    def paths(kind):
        return [name for name, row in files.items() if row["type"] == kind
                and selected(name, row, suite, pattern) and not name.startswith("parsing/")]

    layouts = geometry.collect(grid, paths("geometry"), browser)
    layouts.update(reftest.collect(grid, files, paths("reftest"), browser))
    layouts.update(crashtests.collect(grid, paths("crashtest"), browser))
    for name in paths("visual"):
        if visual_pairs.matches(name):
            layouts[name] = visual_pairs.cases(grid, name, browser)
    for name, row in files.items():
        if not selected(name, row, suite, pattern):
            continue
        row["selected"] = True
        cases = layouts[name] if name in layouts else extract(grid / name, name, row)
        if not cases:
            row.update(status="unadapted", reason=f"no native {row['type']} adapter")
        for case in cases:
            case.update(file=name, id=len(checks),
                        status="unsupported" if case["kind"] == "unsupported" else "not-run")
            checks.append(case)
    return checks


def finish(files, checks):
    for case in checks:
        row = files[case["file"]]
        status = case["status"]
        row[status] = row.get(status, 0) + 1
    for row in files.values():
        if not row.get("selected") or row.get("status") == "unadapted":
            continue
        row["status"] = next((key for key in ("failed", "unsupported", "not-run")
                              if row.get(key)), "adapted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--acceptance", choices=("strict", "grid-1-2"), default="strict",
                        help="grid-1-2 also archives both full JSON reports next to --report")
    parser.add_argument("--suite", choices=SUITES, default="all")
    parser.add_argument("--filter", default="*", help="glob relative to css/css-grid")
    parser.add_argument("--extract-only", action="store_true", help="inventory only, no acceptance")
    parser.add_argument("--wpt-root", type=Path, help="existing read-only Git checkout at pinned REV")
    parser.add_argument("--manifest", type=Path, help="also check upstream WPT v9 MANIFEST.json")
    parser.add_argument("--report", type=Path, help="JSON report with per-file and per-case data")
    parser.add_argument("--browser", type=Path, default=cascade.browser_path(),
                        help="Chromium for static cascade and WPT assertion replay (not layout)")
    args = parser.parse_args()
    normative = args.acceptance == "grid-1-2"
    if normative and (args.extract_only or args.suite != "all" or args.filter != "*"):
        parser.error("Grid 1/2 acceptance requires the complete, executed inventory")
    grid, names = corpus.checkout(args.wpt_root)
    files = inventory.inventory(grid, names)
    pinned_manifest.verify(files, args.manifest)
    checks = collect(grid, files, args.suite, args.filter, args.browser)
    run = sum(c["kind"] != "unsupported" for c in checks)
    print(f"WPT {corpus.REV}: {len(files)} blobs, {run} executable native checks", flush=True)
    with native_session.adapter(normative) as native:
        if not args.extract_only and run:
            evaluate.evaluate(checks)
            wpt_replay.verify(grid, files, checks, args.browser)
            cssom_replay.verify(grid, checks, args.browser)
            definition_replay.verify(grid, checks, args.browser)
            inheritance.verify(grid, checks, args.browser)
            lanes_getters.verify(grid, checks, args.browser)
            lanes_viewport.verify(grid, checks, args.browser)
            lanes_scroll.verify(grid, checks, args.browser)
        finish(files, checks)
        summary = report.summarize(files, checks, args.suite, args.filter, args.extract_only)
        summary["manifest_paths_sha256"] = pinned_manifest.TYPES
        if native:
            summary["native_adapter_sha256"] = native.digest
        if args.manifest:
            summary["manifest_items_sha256"] = pinned_manifest.ITEMS
        stem = args.suite + ("-filtered" if args.filter != "*" else "")
        if args.extract_only:
            stem += "-inventory"
        target = args.report or corpus.CACHE / f"{stem}-report.json"
        review = grid_1_2.assess(grid, files, checks, summary) if normative else None
    report.write(target, files, checks, summary, review)
    return report.exit_code(summary, review)


if __name__ == "__main__":
    raise SystemExit(main())
