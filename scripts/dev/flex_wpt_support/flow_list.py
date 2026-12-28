"""Compare Flex list paint with normally flowed block or inline-block controls."""
from math import isfinite

from . import flow_list_source

TARGETS = {"flexbox_first-line.html", "flexbox_display.html"}


def collect(path, row, browser):
    if path.name not in TARGETS or row["type"] != "reftest":
        return []
    try:
        return flow_list_source.read(path, row, browser)
    except (ValueError, TypeError, IndexError, KeyError, OSError) as exc:
        return [dict(kind="unsupported", name=path.name, reason=f"list: {exc}")]


def _tag(border):
    return f"#{border}" if border else "-"


def _commands(control, probes):
    edge, width = control["border"], control["width"]
    labels = []
    x = y = line = previous = 0
    for item, raw in zip(control["items"], probes, strict=True):
        left, top, w, h = map(float, raw.split())
        if left or top or not all(isfinite(v) and v > 0 for v in (w, h)):
            raise ValueError("invalid list text metrics")
        margin, border = item["margin"], item["border"]
        outer = w + 2*(margin+border)
        if outer > width:
            raise ValueError("overwide item")
        if control["inline"]:
            if x and x + outer > width:
                x, y, line = 0, y+line, 0
            item_width = w + 2*border
        else:
            # Adjacent vertical margins of list items collapse; the list's
            # border keeps the outermost margins inside the list.
            if not edge:
                raise ValueError("block control needs border")
            y -= min(previous, margin)
            previous = margin
            item_width = width - 2*margin
        at, down = edge+x+margin, edge+y+margin
        labels.append([_tag(border), at, down, item_width, h+2*border, item["fill"]])
        labels.append([item["text"], at+border, down+border, w, h, 0])
        if control["inline"]:
            x += outer
            line = max(line, h+2*(margin+border))
        else:
            y += h+2*(margin+border)
    size = [width+2*edge, y+line+2*edge]
    return size, [[_tag(edge), 0, 0, *size, control["fill"]], *labels]


def compare(case, panels, probes):
    (size, commands), = panels
    target, expected = _commands(case["expected"], probes)
    ok = len(commands) == len(expected) and all(abs(a-b) <= .001 for a, b in zip(size, target, strict=True))
    for a, b in zip(commands, expected):
        ok &= a[0] == b[0] and a[5] == b[5] and all(abs(u-v) <= .001 for u, v in zip(a[1:5], b[1:5]))
    return dict(status="passed" if ok else "failed", actual=panels, control=[target, expected])
