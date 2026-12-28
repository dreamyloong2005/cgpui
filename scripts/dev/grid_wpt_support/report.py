"""Coverage accounting. A skipped or unclassified test cannot pass the gate."""
from collections import Counter
import json

from .corpus import REV, TREE
from .pinned_manifest import AUTOMATIC
from .report_store import publish


def counts(entries):
    return dict(sorted(Counter(entries).items()))


def summarize(files, cases, suite, pattern, extract_only):
    selected = [entry for entry in files.values() if entry.get("selected")]
    metrics = Counter()
    for case in cases:
        if case["kind"] != "geometry":
            continue
        total = len(case["checks"])
        if "differences" in case:
            metrics["passed"] += total - len(case["differences"])
            metrics["failed"] += len(case["differences"])
        else:
            metrics["not-run"] += total
    summary = {
        "revision": REV, "grid_tree": TREE,
        "method": "native WPT adapters; upstream CSSOM and checkLayout replay, not browser layout",
        "cssom_replay": counts(c["cssom_replay"] for c in cases if "cssom_replay" in c),
        "definition_replay": counts(c["definition_replay"] for c in cases if "definition_replay" in c),
        "paired_track_reads": counts("consistent" if c["paired_track_read"]["consistent"] else "inconsistent"
                                     for c in cases if "paired_track_read" in c),
        "disjoint_track_expectations": counts(c["property"] for c in cases if "conflicts_with" in c),
        "viewport_replay": counts(c["viewport_replay"] for c in cases if "viewport_replay" in c),
        "scrollbar_assertions": sum(c.get("scrollbar_assertions", 0) for c in cases),
        "scrollbar_failures": sum(len(c.get("scrollbar_failures", [])) for c in cases),
        "check_layout_replay": counts(
            outcome for c in cases for outcome in c.get("check_layout", [])),
        "suite": suite, "filter": pattern, "extraction_only": extract_only,
        "inventory": counts(row["type"] for row in files.values()),
        "manifest": counts(row["manifest_type"] for row in files.values() if "manifest_type" in row),
        "automatic_file_status": counts(
            row["status"] for row in selected if row.get("manifest_type") in AUTOMATIC),
        "visual_file_status": counts(
            row["status"] for row in selected if row.get("manifest_type") == "visual"),
        "level3_html": sum(bool(row.get("level3")) for row in files.values()),
        "tentative_html": sum(bool(row.get("tentative")) for row in files.values()),
        "selected_files": len(selected),
        "file_status": counts(row["status"] for row in selected),
        "file_status_by_type": {
            kind: counts(row["status"] for row in selected if row["type"] == kind)
            for kind in sorted({row["type"] for row in selected})},
        "without_grid_lanes_or_intrinsic_repeat_drafts": counts(
            row["status"] for row in selected if not row.get("level3")),
        "checks": counts(case["status"] for case in cases),
        "tentative_checks": counts(c["status"] for c in cases
                                   if files.get(c.get("file"), {}).get("tentative")),
        "failures_by_file": counts(c["file"] for c in cases if c["status"] == "failed" and "file" in c),
        "geometry_metrics": dict(metrics),
        "roundtrip_checks": sum(bool(c.get("roundtrip")) for c in cases
                                if c["status"] in ("passed", "failed")),
        "unadapted_by_type": counts(r["type"] for r in selected if r["status"] == "unadapted"),
        "unsupported_reasons": counts(c["reason"] for c in cases if c["status"] == "unsupported"),
        "kinds": counts(case["kind"] for case in cases),
    }
    summary["clean"] = bool(selected and cases and not extract_only and
                            all(row["status"] == "adapted" for row in selected) and
                            all(case["status"] == "passed" for case in cases))
    summary["full_inventory_accepted"] = (suite == "all" and pattern == "*" and summary["clean"] and
        all(row.get("selected") or row["type"] in ("support", "reference") for row in files.values()))
    return summary


def exit_code(summary, review=None):
    if review is not None:
        return 0 if review["summary"]["accepted"] else 1
    if summary["extraction_only"]:
        return 0 if summary["selected_files"] else 2
    full = summary["suite"] == "all" and summary["filter"] == "*"
    return 0 if summary["clean"] and (not full or summary["full_inventory_accepted"]) else 1


def _print_review(review):
    metrics = review["summary"]
    verdict = "accepted" if metrics["accepted"] else "rejected"
    errors = metrics["coverage_errors"]
    blockers, unadapted = review["blockers"], review["unadapted"]
    print(f"Grid 1/2 {verdict}: {len(errors)} coverage errors, "
          f"{len(unadapted)} unadapted files, {len(blockers)} blocking checks")
    for error in errors:
        print(f"Coverage error: {error}")
    for name in unadapted[:10]:
        print(f"Unadapted: {name}")
    for entry in blockers[:10]:
        detail = entry.get("error") or entry.get("reason") or entry["status"]
        if "differing_pixels" in entry:
            detail = f"{detail}, {entry['differing_pixels']} differing pixels"
        if diagnosis := entry.get("diagnosis"):
            detail = f"{detail}, {diagnosis['rule']} ({diagnosis['issue']})"
        print(f"Blocker #{entry['id']} {entry['file']}:{entry['line']} {entry['kind']}: {detail}")


def write(path, files, cases, summary, review=None):
    if review is not None:
        companion = path.with_name(path.stem + ".grid-1-2.json")
        summary = dict(summary, grid_1_2=review["summary"], assessment_report=companion.name)
    archive = publish(path, dict(summary=summary, files=files, cases=cases), review)
    print(json.dumps({k: v for k, v in summary.items() if k != "unsupported_reasons"}, indent=2))
    print(f"Report: {path}")
    if review is not None:
        print(f"Grid 1/2 assessment: {companion}")
        print(f"Grid 1/2 archive: {archive}")
        _print_review(review)
        return
    failures = [c for c in cases if c["status"] == "failed"]
    for c in failures[:10]:
        if c.get("first_difference"):
            if "differing_half_pixel_cells" in c:
                difference = f"{c['differing_half_pixel_cells']} differing half-pixel cells"
            elif "differing_eighth_pixel_cells" in c:
                difference = f"{c['differing_eighth_pixel_cells']} differing horizontal 1/8-pixel cells"
            elif c.get("comparison_scale", 1) > 1:
                difference = f"{c['differing_pixels']} differing cells at {c['comparison_scale']}x"
            else:
                difference = f"{c['differing_pixels']} differing pixels"
            print(f"{c['file']}:{c['line']} {difference}: {c['first_difference']}")
            continue
        got = c.get("error", c.get("differences", c.get("actual")))
        message = (f"expected {str(c['expected'])[:120]}, got {str(got)[:120]}"
                   if not c.get("differences") else str(c["differences"][0]))
        print(f"{c['file']}:{c['line']} {c['kind']}: {message}")
