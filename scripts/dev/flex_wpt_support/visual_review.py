"""Prepare a review packet: python -B -m flex_wpt_support.visual_review --report FILE.json"""
import argparse
from hashlib import sha256
import json
from pathlib import Path

from grid_wpt_support.cascade import browser_path
from . import corpus, evaluate, inventory, protocol, provenance, visual_paint, visual_pixels


def capture(cases):
    batch, spans = [], []
    for case in cases:
        start = len(batch)
        batch.extend(protocol.requests(case))
        split = len(batch)
        batch.extend(visual_paint.requests(case))
        spans.append((slice(start, split), slice(split, len(batch))))
    results = protocol.run(batch)
    if len(results) != len(batch) or any(status != "ok" for status, _ in results):
        raise ValueError("missing visual response or native error: " +
                         repr([v for s, v in results if s != "ok"]))
    for case, (geometry, paint) in zip(cases, spans, strict=True):
        case.update(evaluate.compare(case, results[geometry]))
        if case["status"] != "unsupported" or case["review"]["human_verdict"] is not None:
            raise ValueError("unexpected automatic visual verdict")
        for i, (_, answer) in enumerate(results[paint]):
            bounds, stream = answer.split("|")
            frames = protocol.rectangles(case["boxes"][i], bounds)
            if frames != case["actual"][i]:
                raise ValueError("visual geometry diverged from native layout")
            image, info = visual_pixels.render(frames[0], stream)
            fields = case["panels"][i]["items"]
            if sorted(info["glyph_runs"]) != sorted(f["label"] for f in fields if f["label"]):
                raise ValueError("missing native label")
            info.update(request=batch[paint.start+i], response=answer)
            case["observations"][i]["paint"] = info
            yield info, image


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
    rows = {n: r for n, r in inventory.inventory(folder, names).items() if r["type"] == "visual"}
    cases = evaluate.collect(folder, rows, args.browser)
    if len(rows) != 16 or set(rows) != {c["file"] for c in cases} or len(cases) != len(rows):
        raise ValueError("incomplete visual inventory")
    images = list(capture(cases))
    if not before.get("inputs_sha256") or before != provenance.workspace():
        raise ValueError("workspace changed while producing visual evidence")
    write(target, folder, before, provenance.environment(args.browser), cases, images)


def write(target, folder, before, tools, cases, images):
    directory = target.with_suffix(".images")
    directory.mkdir(parents=True, exist_ok=False)
    for index, (info, image) in enumerate(images, 1):
        path = directory / f"{index:02}.png"
        path.write_bytes(image)
        info["png"] = path.relative_to(target.parent).as_posix()
    for case in cases:
        case["source_sha256"] = sha256((folder / case["file"]).read_bytes()).hexdigest()
    packet = dict(revision=corpus.REV, workspace=before, tools=tools,
                  stable_inputs=True, review_required=len(cases), panels=len(images), cases=cases,
                  method="CGPUI Flex layout, PaintList and glyph atlas masks; CPU composition at 1x. "
                         "Individual panels, not full browser pages or GPU screenshots. "
                         "Link underline is an adapter using native font metrics.")
    with target.open("x", encoding="utf-8") as report:
        json.dump(packet, report, indent=2, ensure_ascii=False)
    print(f"{len(cases)} pending human reviews; {len(images)} panels: {target}")


if __name__ == "__main__":
    main()
