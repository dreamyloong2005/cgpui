"""Native adaptation of Flexbox Level 2 balancing and retained-layout tests."""
from math import floor, isfinite
from pathlib import Path

from .balance_boxes import appearance, native, paint
from .balance_reference import expected
from .balance_source import Source, cascade, mutate
from .reference_pixels import raster


def _case(path, row, name):
    url, = row["urls"]
    if url != "/css/css-flexbox/" + name or any(v["metadata"] for v in row["variants"]):
        raise ValueError("unexpected manifest URL or metadata")
    source = Source(path, url)
    source.validate_program(row["type"])
    if source.refs != row["references"]:
        raise ValueError("reference link does not match the manifest")
    body = cascade(source)
    boxes = [native(root, body, row["type"] == "reftest") for root in source.roots]
    case = dict(kind="balance", name=name, boxes=boxes)
    if row["type"] == "crashtest":
        return dict(case, comparison="layout-completed", expected=len(boxes))
    root, = source.roots
    if row["type"] == "testharness":
        widths = [[i, int(n["attrs"]["data-expected-width"])]
                  for i, n in enumerate(root["children"], 1) if "data-expected-width" in n["attrs"]]
        return dict(case, comparison="checkLayout-offsetWidth", expected=widths)
    if source.executable:
        mutate(source)
        case.update(before=boxes, boxes=[native(root, body, True)])
    (ref, relation), = source.refs
    if relation != "==" or ref not in {url[:-5] + "-ref.html", "/css/reference/ref-filled-green-100px-square.xht"}:
        raise ValueError("unexpected balance control")
    reference = path.parents[3] / ref.lstrip("/")
    return dict(case, comparison="caption-relative-solid-rgb", layer=appearance(root, body), diagram=True,
                reference=ref, expected=expected(reference, ref, source.caption))


def collect(path: Path, row: dict) -> list[dict]:
    if path.parent.name != "balance" or not path.stem.startswith(("balance-", "webkit-box-")):
        return []
    if row["type"] not in {"reftest", "testharness", "crashtest"}:
        return []
    name = "balance/" + path.name
    try:
        return [_case(path, row, name)]
    except (ValueError, TypeError, KeyError, OSError) as exc:
        return [dict(kind="unsupported", name=name, reason=f"balance: {exc}")]


def compare(case, results: list[list[list[float]]]) -> dict:
    try:
        for box, frames in zip(case["boxes"], results, strict=True):
            if len(frames) != 1 + sum(1 + len(child.get("children", [])) for child in box["children"]):
                raise ValueError("missing or extra native item")
            for frame in frames:
                if len(frame) != 4 or not all(map(isfinite, frame)) or min(frame[2:]) < 0:
                    raise ValueError("invalid native rectangle")
        if case["comparison"] == "layout-completed":
            actual = len(results)
            return dict(status="passed" if actual == case["expected"] else "failed", actual=actual)
        frames, = results
        if case["comparison"] == "checkLayout-offsetWidth":
            actual = [[i, floor(frames[i][2] + .5)] for i, _ in case["expected"]]
            return dict(status="passed" if actual and actual == case["expected"] else "failed", actual=actual)
        if case["comparison"] != "caption-relative-solid-rgb":
            raise ValueError("unknown comparison")
        actual = paint(case["layer"], frames)
        observed, target = raster(actual), raster(case["expected"])
        count = 0
        if observed != target:
            count = sum(observed[i:i+3] != target[i:i+3] for i in range(0, len(target), 3))
        return dict(status="failed" if count else "passed", actual=actual, differing_pixels=count)
    except (ValueError, TypeError, IndexError, OverflowError) as exc:
        return dict(status="failed", actual=results, reason=str(exc))
