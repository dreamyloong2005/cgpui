"""WPT interactions between flex paint order, text runs and stacking contexts."""
from math import isfinite
import re

from .reference_pixels import compare_ink
from . import flow_list, stack_ink_source

TARGET = re.compile(r"(?:flex-item-z-ordering-00[134]|order-painting|flexible-order|"
                    r"flexbox-items-as-stacking-contexts-002|text-overflow-on-flexbox-001)\.html")


def collect(path, row, browser=None):
    if path.name in flow_list.TARGETS:
        return flow_list.collect(path, row, browser)
    if row["type"] != "reftest" or not TARGET.fullmatch(path.name):
        return []
    from .flow_stack_source import read
    try:
        return [dict(name=path.name, reference=row["references"][0][0], **read(path, row, browser))]
    except (TypeError, KeyError, ValueError, IndexError) as error:
        return [dict(kind="unsupported", name=path.name, reason="stack: " + str(error))]


def requests(case, request):
    queries = []
    for box, layer in zip(case["boxes"], case["layers"], strict=True):
        fields = []
        for item in layer:
            fields.extend([item["fill"] if item["fill"] is not None else -1, item.get("z", 0),
                           2 if item.get("relative") else int(item.get("positioned", False)), 0])
        queries.append(" ".join(["stack", case["mode"], request(box).removeprefix("layout "), *map(str, fields)]))
    queries.extend(request(probe) for probe in case.get("probes", []))
    queries.extend(stack_ink_source.atlases(case.get("probes", []), request))
    if case["mode"] == "clip":
        queries.append("css " + case["css"])
    return queries


def _decode(raw, clipped=False):
    width, height, count, *fields = raw.split()
    stride = 11 if clipped else 6
    if len(fields) != int(count)*stride or int(count) < 1:
        raise ValueError("truncated stack")
    commands = []
    for j in range(0, len(fields), stride):
        label, *coords, color = fields[j:j+6]
        x, y, w, h = map(float, coords)
        if not all(map(isfinite, (x, y, w, h))) or min(w, h) <= 0 or not 0 <= int(color) <= 0xffffff:
            raise ValueError("invalid paint dimensions")
        commands.append([label, x, y, w, h, int(color)])
        if clipped:
            clip = list(map(float, fields[j+6:j+stride]))
            if not all(map(isfinite, clip)) or min(clip[2:]) <= 0:
                raise ValueError("invalid clip or weight")
            commands[-1].extend(clip)
    if not all(isfinite(float(n)) and float(n) >= 0 for n in (width, height)):
        raise ValueError("invalid panel")
    return [float(width), float(height)], commands


def compare(case, answers):
    if case["mode"] in ("labels", "list", "clip"):
        from . import stack_ink
        return stack_ink.compare(case, answers, compare_layout)
    return compare_layout(case, answers)


def compare_layout(case, answers):
    count = len(case["boxes"])
    clipped = case["mode"] == "clip"
    if len(answers) != count + len(case.get("probes", [])) + int(clipped):
        raise ValueError("missing panel results")
    panels = [_decode(raw, clipped) for raw in answers[:count]]
    if case["mode"] == "list":
        return flow_list.compare(case, panels, answers[count:])
    if clipped:
        from . import flow_stack_text_clip
        return flow_stack_text_clip.compare(case, panels, answers[count:])
    if case["mode"] == "siblings":
        actual, top = [], 0
        for ((_, height), commands), images in zip(panels, case["images"], strict=True):
            if ([c[1:5] for c in commands if c[0] == "@"] != images or
                    any(c[0] not in ("-", "@") for c in commands)):
                return dict(status="failed", actual=panels, reason="unexpected source-less image order")
            actual.extend([x, y+top, w, h, fill] for label, x, y, w, h, fill in commands if label == "-")
            top += height
        return compare_ink(case, actual)
    if case["mode"] == "display":
        (_, commands), = panels
        if any(c[0] != "-" for c in commands) or len(commands) != len(case["layers"][0]):
            raise ValueError("unexpected display transition paint")
        return compare_ink(case, [c[1:] for c in commands])
    from .flow_stack_text import compare_labels
    return compare_labels(case, panels, answers[count:])
