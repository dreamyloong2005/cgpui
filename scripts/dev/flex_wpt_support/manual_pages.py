"""Record both media for all 13 paged manual WPTs without assigning verdicts."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

from grid_wpt_support.cascade import browser_path
from . import corpus, inventory, manual_page_case, manual_page_pixels, protocol, provenance
from .reference_labels import defaults


def inputs(folder, rows, face, em):
    cases = []
    for name, row in rows.items():
        if row["type"] != "manual" or row["review"]["mode"] != "paged":
            continue
        if row["urls"] != ["/css/css-flexbox/" + name] or row["review"]["human_verdict"] is not None:
            raise ValueError("unexpected manual page manifest")
        path = folder / name
        versions = [manual_page_case.collect(path, row, face, em, print_media) for print_media in (False, True)]
        cases.append(dict(file=name, review=row["review"], status="unsupported", versions=versions,
                          source_sha256=sha256(path.read_bytes()).hexdigest()))
    if len(cases) != 13:
        raise ValueError("incomplete paged inventory")
    return cases


def capture(cases):
    versions = [version for c in cases for version in c["versions"]]
    batch = [manual_page_case.request(v) for v in versions]
    for v, query, (status, value) in zip(versions, batch, protocol.run(batch), strict=True):
        if status != "ok":
            raise ValueError("native page: " + value)
        v.update(request=query, response=value, **manual_page_pixels.decode(v, value))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--browser", type=Path, default=browser_path())
    parser.add_argument("--wpt-root", type=Path)
    args = parser.parse_args()
    folder, names = corpus.checkout(args.wpt_root)
    target = args.report.resolve()
    if target.is_relative_to(folder.parents[1].resolve()) or target.suffix != ".json" or target.exists():
        parser.error("choose a new .json file outside the read-only WPT checkout")
    before = provenance.workspace()
    cases = inputs(folder, inventory.inventory(folder, names), *defaults(args.browser))
    capture(cases)
    if not before.get("inputs_sha256") or before != provenance.workspace():
        raise ValueError("workspace changed during manual capture")
    write(target, before, provenance.environment(args.browser), cases)


def write(target, before, tools, cases):
    packet = dict(revision=corpus.REV, workspace=before, tools=tools,
                  stable_inputs=True, review_required=len(cases), cases=cases,
                  method="CGPUI Flex, per-page native box draws, clips and text atlas, 1x CPU composition. "
                         "Native line and item breaks; host adapts media rules, UA headings and document flow. "
                         "Letter landscape 864x576 CSS px print area; not a browser print preview.")
    target.parent.mkdir(parents=True, exist_ok=True)
    with target.open("x", encoding="utf-8") as report:
        json.dump(packet, report, ensure_ascii=False)
    print(f"{len(cases)} pending human reviews: {target}")


if __name__ == "__main__":
    main()
