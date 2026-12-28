"""Independent file, URL and assertion accounting for the pinned inventory."""
from collections import Counter, defaultdict
import json
from pathlib import Path
import platform
import tempfile

from . import corpus, pinned_manifest, reference_evidence

STATES = ("failed", "unsupported", "not-run", "unadapted", "passed")


def summarize(files, selected, checks, pattern, suite, extract):
    totals = defaultdict(Counter)
    for check in checks:
        if check["file"] not in selected or check["status"] not in STATES:
            raise ValueError("invalid assertion attribution")
        totals[check["file"]][check["status"]] += 1
    outcomes = Counter()
    by_type = defaultdict(Counter)
    for name, row in selected.items():
        counts = totals[name]
        row["assertions"] = dict(counts)
        state = next((s for s in STATES if counts[s]), "unadapted")
        row["status"] = state
        outcomes[state] += len(row["urls"])
        by_type[row["type"]][state] += len(row["urls"])
    urls = [url for row in files.values() for url in row["urls"]]
    if len(set(urls)) != len(urls):
        raise ValueError("duplicate WPT URL")
    clean = bool(checks and outcomes["passed"] and set(outcomes) == {"passed"} and not extract)
    full = suite == "all" and pattern == "*" and sum(outcomes.values()) == len(urls)
    evidence = reference_evidence.classify(selected, checks)
    native = evidence.keys() <= reference_evidence.NATIVE
    return dict(revision=corpus.REV, tree=corpus.TREE, manifest_sha256=pinned_manifest.ITEMS,
                platform=platform.platform(), python=platform.python_version(),
                mode="CGPUI native adaptations", suite=suite, filter=pattern, extract_only=extract,
                source_files=len(files), inventory=dict(Counter(r["type"] for r in files.values())),
                test_urls=len(urls), selected_urls=sum(outcomes.values()), urls=dict(outcomes),
                by_type=dict(by_type), checks=dict(Counter(c["status"] for c in checks)),
                reference_evidence=evidence, selected_passed=clean, full_inventory_accepted=full and clean and native)


def write(target, files, checks, summary):
    target = Path(target).absolute()
    target.parent.mkdir(parents=True, exist_ok=True)
    doc = dict(summary=summary, files=files, cases=checks)
    with tempfile.TemporaryDirectory(dir=target.parent) as tmp:
        pending = Path(tmp) / "report.json"
        pending.write_text(json.dumps(doc, ensure_ascii=False, allow_nan=False, indent=2) + "\n",
                           encoding="utf-8")
        pending.replace(target)
