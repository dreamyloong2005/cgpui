"""Run native CGPUI assertions against the pinned css/css-flexbox WPT tree."""
import argparse
from fnmatch import fnmatchcase
import json
from pathlib import Path

from flex_wpt_support import corpus, evaluate, inventory, provenance, report
from flex_wpt_support import review_packets, review_binding
from grid_wpt_support.cascade import browser_path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--filter", default="*", help="glob relative to css/css-flexbox/")
    parser.add_argument("--suite", default="all", choices=(
        "all", "testharness", "reftest", "print-reftest", "manual", "visual", "crashtest"))
    parser.add_argument("--extract-only", action="store_true", help="inventory, not acceptance")
    parser.add_argument("--wpt-root", type=Path, help="existing read-only WPT checkout at pinned revision")
    parser.add_argument("--manifest", type=Path)
    parser.add_argument("--browser", type=Path, default=browser_path(),
                        help="browser for the hidden style cascade only")
    parser.add_argument("--report", type=Path)
    parser.add_argument("--review-dir", type=Path, help="new directory for all 37 human review captures")
    parser.add_argument("--verdicts", type=Path, help="human decisions to verify against new captures")
    args = parser.parse_args()
    if args.verdicts and not args.review_dir:
        parser.error("--verdicts requires a fresh --review-dir")
    if args.review_dir and (args.extract_only or args.suite != "all" or args.filter != "*"):
        parser.error("review evidence requires the complete native run")
    folder, names = corpus.checkout(args.wpt_root)
    if args.review_dir:
        review_packets.validate(args.review_dir, folder, args.report)
    files = inventory.inventory(folder, names, args.manifest)
    selected = {name: row for name, row in files.items() if row["urls"]
                and (args.suite == "all" or row["type"] == args.suite) and fnmatchcase(name, args.filter)}
    initial = provenance.workspace()
    checks = evaluate.collect(folder, selected, args.browser)
    if not args.extract_only:
        evaluate.evaluate(checks)
    tools = provenance.environment(args.browser)
    if args.review_dir:
        review_packets.record(args.review_dir, folder, selected, checks, args.browser, initial, tools)
    final = provenance.workspace()
    stable = bool(initial.get("inputs_sha256")) and initial == final
    if args.verdicts and stable:
        review_binding.apply(checks, initial, json.loads(args.verdicts.read_bytes()))
    summary = report.summarize(files, selected, checks, args.filter, args.suite, args.extract_only)
    summary.update(workspace=initial, workspace_after=final, stable_inputs=stable, tools=tools)
    if args.review_dir:
        summary.update(review_directory=str(args.review_dir), review_captures=37,
                       human_decisions=sum(c.get("review", {}).get("human_verdict") is not None for c in checks))
    if not stable:
        summary.update(full_inventory_accepted=False, selected_passed=False)
    stem = args.suite + ("-filtered" if args.filter != "*" else "")
    stem += "-inventory" if args.extract_only else ""
    target = args.report or corpus.CACHE / f"{stem}-report.json"
    if target.resolve().is_relative_to(folder.parents[1].resolve()):
        parser.error("the WPT checkout is read-only")
    report.write(target, files, checks, summary)
    print(json.dumps(summary, indent=2))
    print(target)
    if not selected:
        return 2
    if args.extract_only:
        return 0
    key = "full_inventory_accepted" if args.suite == "all" and args.filter == "*" else "selected_passed"
    return 0 if summary[key] else 1


if __name__ == "__main__":
    raise SystemExit(main())
