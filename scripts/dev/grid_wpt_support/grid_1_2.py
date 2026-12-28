"""A separate Grid 1/2 assessment. Never edit the strict WPT verdicts."""
from hashlib import sha256
import subprocess

from . import corpus, pinned_manifest, track_proof, spanning_proof
from . import content_proof, float_baseline_proof, margin_baseline_proof
from . import justify_baseline_proof, fallback_baseline_proof, canvas_proof, outer_cb_proof
from . import dominant_baseline_proof, mixed_baseline_proof, mixed_baseline_controls, auto_margin_proof
from . import scroll_area_proof, subgrid_area_proof, export_order_proof, static_baseline_proof
from . import static_overflow_proof, static_image_proof
from . import shorthand_proof, cyclic_baseline_proof, baseline_safety_proof, lanes_baseline_safety
from .report import counts

# Ordered adapter work, *not* outcomes or expectations. In addition to
# verifying every WPT source, detect losing part of a multi-check file or
# moving a failing test into the draft bucket.
WORK = "8dee128d274c9daa39361340f134a41c0ec069816d3865e5bba4a71bc527c602"
PROBE_ERRORS = (OSError, subprocess.SubprocessError, ValueError, KeyError, IndexError)


def fingerprint(files, checks):
    digest = sha256()
    for c in checks:
        row = files[c["file"]]
        digest.update(f"{c['file']}\t{c['line']}\t{c['kind']}\t{int(row['level3'])}\t{int(row['tentative'])}\n".encode())
    return digest.hexdigest()


def coverage_errors(files, checks, summary):
    errors = []
    if summary["suite"] != "all" or summary["filter"] != "*" or summary["extraction_only"]:
        errors.append("not a full run")
    if (summary.get("manifest_paths_sha256") != pinned_manifest.TYPES
            or summary["revision"] != corpus.REV or summary["grid_tree"] != corpus.TREE):
        errors.append("missing pinned manifest")
    if len(summary.get("native_adapter_sha256") or "") != 64:
        errors.append("missing adapter identity")
    tested = {c["file"] for c in checks}
    if not tested or tested != {n for n, row in files.items() if row.get("manifest_type") != "support"}:
        errors.append("incomplete test selection")
    if any(not files[n].get("selected") or files[n].get("status") not in ("adapted", "failed") for n in tested):
        errors.append("unexecuted files")
    if any(i != c.get("id") for i, c in enumerate(checks)) or fingerprint(files, checks) != WORK:
        errors.append("incomplete or changed adapter inventory")
    for key, total in (("geometry_metrics", 66100), ("check_layout_replay", 65070), ("cssom_replay", 1634),
                       ("definition_replay", 228), ("viewport_replay", 7)):
        if sum(summary[key].get(status, 0) for status in ("passed", "failed")) != total:
            errors.append("missing or changed " + key)
    if summary["scrollbar_assertions"] != 36 or summary["paired_track_reads"] != {"consistent": 152}:
        errors.append("incomplete scrollbar assertions or inconsistent track reads")
    return errors


def _scope(row):
    if row["level3"]:
        return "level3"
    return "tentative" if row["tentative"] else "grid_1_2"


def _draft_difference(c):
    # Transport failures, bad replay, missing references and unhandled
    # comparators must still stop the gate, even in draft-only fixtures.
    if c["kind"] == "resolved":
        return not c.get("error") and bool(c.get("actual")) and bool(c.get("expected"))
    if c["kind"] != "reftest":
        return False
    if c.get("error") == "different baseline advances":
        return bool(c.get("frame") and c.get("expected_frame") and c["frame"] != c["expected_frame"])
    if c.get("error") == "different intrinsic panel paint":
        return bool(c.get("actual_sha256") and c.get("reference_sha256")
                    and c["actual_sha256"] != c["reference_sha256"])
    return (c.get("error") in (None, "different scroll paint", "different named panel paint or geometry")
            and c.get("differing_pixels", 0) > 0 and bool(c.get("first_difference")))


def _proofs(grid, checks, errors):
    proofs = {}
    for module in (track_proof, spanning_proof, content_proof, canvas_proof, outer_cb_proof, auto_margin_proof,
                   float_baseline_proof, margin_baseline_proof, justify_baseline_proof,
                   fallback_baseline_proof, dominant_baseline_proof, scroll_area_proof, subgrid_area_proof,
                   export_order_proof, static_baseline_proof, static_overflow_proof, static_image_proof,
                   shorthand_proof, cyclic_baseline_proof, baseline_safety_proof):
        try:
            results = module.verify(grid, checks)
            if proofs.keys() & results.keys():
                raise ValueError("ambiguous evidence")
            proofs.update(results)
        except PROBE_ERRORS as error:
            # The raw WPT must remain available if an additional probe fails.
            errors.append(f"{module.__name__}: {error}")
    return proofs


def assess(grid, files, checks, summary):
    errors = coverage_errors(files, checks, summary)
    complete = not errors
    proofs = _proofs(grid, checks, errors)
    # Never merge these with the Level 1/2 proofs: a draft geometry
    # difference must neither excuse a Grid failure nor hide a bad replay.
    try:
        draft_proofs = lanes_baseline_safety.verify(grid, checks, proofs)
    except PROBE_ERRORS as error:
        errors.append(f"{lanes_baseline_safety.__name__}: {error}")
        draft_proofs = {}
    diagnoses = mixed_baseline_proof.diagnose(grid, checks)
    if complete:
        for index, diagnosis in diagnoses.items():
            try:
                diagnosis["native_controls"] = mixed_baseline_controls.observe(checks[index], checks[index+1:index+3])
            except PROBE_ERRORS as error:
                diagnosis["control_error"] = str(error)
    result = dict(blockers=[], conflicts=[], reference_content=[], draft_differences=[])
    for c in checks:
        if c["status"] == "passed" and not c.get("native_error"):
            continue
        entry = {key: c[key] for key in ("id", "file", "line", "kind", "status", "error", "reason",
                                         "property", "first_difference", "differing_pixels") if key in c}
        entry["scope"] = _scope(files[c["file"]])
        category = "blockers"
        if c["status"] == "failed" and not c.get("native_error"):
            if entry["scope"] == "level3":
                if proof := draft_proofs.get(c["id"]):
                    entry["evidence"] = proof
                    category = "draft_differences"
                elif _draft_difference(c):
                    category = "draft_differences"
            elif proof := proofs.get(c["id"]):
                entry["evidence"] = proof
                category = ("reference_content" if proof["rule"] in ("reference-caption", "completed-input-caption")
                            else "conflicts")
        if category == "blockers" and c["id"] in diagnoses:
            entry["diagnosis"] = diagnoses[c["id"]]
        result[category].append(entry)
    selected = {name: _scope(row) for name, row in files.items() if row.get("selected")}
    unexecuted = [name for name in selected if files[name]["status"] == "unadapted"]
    blocking = {x["file"] for x in result["blockers"]}.union(unexecuted)
    metrics = dict(
        accepted=not (errors or blocking), blocking_files=len(blocking),
        categories={k: dict(checks=len(v), files=len({x["file"] for x in v})) for k, v in result.items()},
        rules=counts(x["evidence"]["rule"] for k in ("conflicts", "reference_content") for x in result[k]),
        raw_by_scope={k: dict(files=counts(files[n]["status"] for n in selected if selected[n] == k),
                              checks=counts(c["status"] for c in checks if selected.get(c["file"]) == k))
                      for k in ("grid_1_2", "tentative", "level3")},
        native_adapter_sha256=summary.get("native_adapter_sha256"),
        coverage_errors=errors, adapter_work_sha256=fingerprint(files, checks))
    return dict(summary=metrics, revision=corpus.REV, method=summary["method"],
                full_inventory_accepted=summary["full_inventory_accepted"], unadapted=unexecuted, **result)
