"""Paint the independently measured inline, ordered and table references."""
from math import isfinite
from .row_ink_atlas import word
from .row_ink_control import _paint


def _lines(item, x, y, probes):
    for label, probe in zip(item["text"].split("\0"), probes, strict=True):
        spacing, width, height, atlas = probe.split(maxsplit=3)
        if not all(isfinite(n) and 0 < n <= 2048 for n in map(float, (spacing, width, height))):
            raise ValueError("invalid isolated line metrics")
        yield word(atlas, label, x, y, item["ink"], text_spaces=True)
        y += float(height)


def rows(panel, target, probes):
    commands = []
    labels = iter(probes)
    for item, box in zip(panel["items"], target, strict=True):
        if item["fill"] is not None:
            commands.append(_paint("R", box, item["fill"]))
        if "border" in item:
            commands.append(_paint("B 1", box, item["border"]))
        if item["text"]:
            commands.extend(_lines(item, *box[:2], next(labels, [])))
    if next(labels, None) is not None:
        raise ValueError("extra run probes")
    return " ".join([str(len(commands)), *commands])


def table(panel, target, probes):
    # The existing control computes table row heights, vertical alignment,
    # row spans and the blank strut. It uses only standalone measurements.
    commands = [_paint("R", rect, rgb) for *rect, rgb in target["reference_ink"]]
    items = sorted(panel["items"], key=lambda i: i["text"])
    for item, (text, x, y) in zip(items, target["reference_labels"], strict=True):
        if text != item["text"]:
            raise ValueError("unrelated table control")
        commands.extend(_lines(item, x, y, probes[item["probe"]]))
    return " ".join([str(len(commands)), *commands])
