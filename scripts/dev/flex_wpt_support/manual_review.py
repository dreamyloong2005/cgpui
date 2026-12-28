"""Prepare a native interaction packet: python -B -m flex_wpt_support.manual_review --report FILE.json"""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path

from grid_wpt_support.cascade import browser_path
from . import corpus, inventory, manual_animation, manual_hover, manual_trace, protocol, provenance
from .reference_labels import defaults


def inputs(folder, rows, face, em):
    cases = []
    for name, row in rows.items():
        if row["type"] != "manual" or row["review"]["mode"] == "paged":
            continue
        path = folder / name
        if row["urls"] != ["/css/css-flexbox/" + name] or row["review"]["human_verdict"] is not None:
            raise ValueError("expected pending manual URL")
        if row["review"]["mode"] == "hover-transition":
            case = manual_hover.collect(path, row, face, em)
        else:
            case = manual_animation.collect(path, row, em)
        cases.append(dict(case, file=name, review=row["review"], status="unsupported",
                          source_sha256=sha256(path.read_bytes()).hexdigest()))
    if Counter(c["review"]["mode"] for c in cases) != {"continuous-animation": 1, "hover-transition": 7}:
        raise ValueError("incomplete interaction set")
    return cases


def capture(cases):
    requests = [manual_trace.request(c) for c in cases]
    responses = protocol.run(requests)
    images = {}
    for c, query, (status, value) in zip(cases, requests, responses, strict=True):
        if status != "ok":
            raise ValueError(c["file"] + ": " + value)
        c.update(request=query, **manual_trace.decode(c, value, images))
    return images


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
    stamp = provenance.workspace()
    rows = inventory.inventory(folder, names)
    face, em = defaults(args.browser)
    cases = inputs(folder, rows, face, em)
    images = capture(cases)
    if not stamp.get("inputs_sha256") or stamp != provenance.workspace():
        raise ValueError("workspace changed while recording manual evidence")
    write(target, stamp, provenance.environment(args.browser), face, em, cases, images)


def write(target, stamp, tools, face, em, cases, images):
    packet = dict(revision=corpus.REV, workspace=stamp, stable_inputs=True, tools=tools,
                  family=face, em=em, review_required=len(cases), cases=cases, images=images,
                  method="CGPUI retained tree and PaintList at sampled times, CSS ease timeline adapter, "
                         "native flex longhand interpolation; synthetic enter and exit hit tests. "
                         "Height sampled every 10ms; transitions every 50ms with 1ms and 1001ms probes.")
    target.parent.mkdir(parents=True, exist_ok=True)
    with target.open("x", encoding="utf-8") as out:
        json.dump(packet, out, ensure_ascii=False)
    print(f"{len(cases)} pending human reviews; {sum(len(c['frames']) for c in cases)} samples: {target}")


if __name__ == "__main__":
    main()
