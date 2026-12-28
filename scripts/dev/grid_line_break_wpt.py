"""Supplemental CSS Break Grid natural line continuations. Outside the css-grid gate."""
from typing import NamedTuple

import grid_break_wpt as common
from grid_wpt_support.break_panels import Boxes, Panel, corner
from grid_wpt_support.break_tracks import intrinsic, pixels, project, rows

PIN = {
    10: "0e6ed315736905dc36e01056629df5f483b7907a29d13cc89d4e326ccd1eb447",
    11: "c23fa46c19c187f2ef6535eff4ea530656242758a8d03d6e9d025d8f5dc59254",
    12: "cc33aeee50203b0a232872b90b8e4bf2e75095eba6f15bc13d6ede0f07b8a9d2",
    13: "3a072aae1483ca37427afbed2e0ce3ff6da12d100a736a3a7a66a22ecfc5947b",
    15: "f95bc5af424b2abc0478d6682afd91eeb723e40d20d0accd82f7d95356ad017f",
    19: "a7924abf67e00729180f63220df4a7ead212116331fc13a36c42d1a55c6831f0",
    21: "cd06de158e984ecbfbad2ffdff53c66abb4abc92f744e22232a24685b705564e",
    23: "87c69ea6d679466d8143bbdbb2869768a684418a727d910d10371a9c4fed264a",
    24: "e2106c5e084855d3b6d2823a98173ab403d9ccd224840c61418f7070806dca55",
    25: "12781deb317758e6edd7f8443d964f255338de6e768932204fb09d8fda665307",
    30: "c3241400241f9cc4426a7b4ded4fe25c372809742dd68b5c90a019601aef6a4c",
    31: "e013731404c5fcb3bc232e63f24d90d216eda6de82e771ebae6db829bb6a0b30",
}


class Lines(NamedTuple):
    panel: Panel
    heights: list
    extent: int
    sources: list
    fills: list


def mask(style, children):
    x, w, h = (pixels(style[key]) for key in ("left", "width", "height"))
    if (children or style.get("position") != "absolute" or style.get("background") != "green" or
            "right" in style or not 0 <= x < x + w <= 100):
        raise ValueError("unexpected overlay")
    return [x, corner(style, "top", "bottom", h), w, h]


def line_heights(item, width):
    style, children = item
    if (style.get("line-height") != "0" or len(children) != 2 or
            any(nested or line.keys() != {"display", "width", "height"} or line["display"] != "inline-block"
                or pixels(line["width"]) != width for line, nested in children)):
        raise ValueError("expected two full-width atomic inlines")
    first, last = (pixels(line["height"]) for line, _ in children)
    if not (0 < first <= 100 and 0 < last <= 100 and first + last > 100):
        raise ValueError("expected one natural line break")
    return first, last


def frame(source):
    boxes = Boxes(source)
    [[(host, contents)]] = boxes.stack
    (grid, items), *overlays = contents
    allowed = {"background", "line-height", "align-self", "grid-area", "grid-column", "height", "break-inside"}
    if (boxes.matches != ["../../reference/ref-filled-green-100px-square.xht"] or
            host["background"] != "red" or host["column-gap"] != "0" or
            host["height"] != "100px" or host["width"] != "100px" or host["columns"] not in ("2", "4") or
            grid["display"] != "grid" or not items or
            grid.keys() - {"display", "grid-template-rows", "grid-template-columns", "grid-template-areas"} or
            any(s.get("background") != "green" or s.keys() - allowed or s.get("align-self", "end") != "end"
                or s.get("break-inside", "avoid") != "avoid" for s, _ in items)):
        raise ValueError("unexpected natural line panel")
    columns = int(host["columns"])
    template = grid.pop("grid-template-rows", "auto")
    if template not in ("auto", "1fr", "minmax(min-content, 10px)", "minmax(0, auto)",
                        "minmax(0, 1fr)", "auto 70px", "auto 40px"):
        raise ValueError("expected a growable first track")
    if "grid-template-areas" in grid:
        if grid["grid-template-areas"] != "'a b' 'c c'" or "grid-template-columns" in grid:
            raise ValueError("unexpected area geometry")
        grid["grid-template-columns"] = "auto auto"  # Two auto-sized columns established by the named areas.
    groups, _ = rows(grid, items, 100 // columns)
    heights = [max(intrinsic(item) for item, _, _ in groups[i]) for i in range(len(groups))]
    if template.startswith("auto "):
        heights[1] = pixels(template.split()[1])
    indices = {id(item): i for i, item in enumerate(items)}
    sources, fills, rects = [], [], []

    def paint(item, x, width, source_y, dest_y, height):
        for rect in project(x, width, dest_y, height):
            sources.append([indices[id(item)], source_y, rect[4]])
            rects.append(rect)
            source_y += rect[4]

    # An atomic inline cannot split. Every second line starts in the
    # second column. Parallel continuations consume the maximum, not sum.
    runs = {id(item): line_heights(item, w) for item, _, w in groups[0] if item[1]}
    if not runs:
        raise ValueError("missing line boxes")
    top = 100 + max(last for _, last in runs.values())
    for item, x, w in groups[0]:
        if item[1]:
            first, last = runs[id(item)]
            inset = heights[0] - first - last if item[0].get("align-self") == "end" else 0
            paint(item, x, w, inset, inset, first)
            paint(item, x, w, inset + first, 100, last)
            fills.extend(project(x, w, inset + first, 100 - inset - first))
            end = 100 + last
        else:
            paint(item, x, w, 0, 0, heights[0])
            end = heights[0]
        if item[0].get("align-self") != "end":
            fills.extend(project(x, w, end, top - end))
    for i, height in enumerate(heights[1:], 1):
        [(item, x, w)] = groups[i]
        if item[1]:
            raise ValueError("unexpected line stack outside first row")
        if item[0].get("break-inside") == "avoid" and top % 100 + height > 100:
            top += -top % 100
        paint(item, x, w, sum(heights[:i]), top, height)
        top += height
    panel = Panel(columns, [], [mask(*overlay) for overlay in overlays], rects + fills)
    return Lines(panel, heights, top, sources, fills)


def compare(case, row):
    if row.get("forced_slices") != []:
        raise ValueError("expected natural item breaks only")
    if not isinstance(row.get("rects"), list) or not isinstance(row.get("fills"), list):
        raise ValueError("missing line paint or background fills")
    missing = common.compare(case.panel, dict(row, rects=row["rects"] + row["fills"]))
    if missing:
        return missing
    if (row.get("rows") != case.heights or row.get("extent") != case.extent or
            row.get("overflow") != case.extent):
        raise ValueError(f"expected continuous rows {case.heights} and fragmented extent {case.extent}")
    sources = row.get("sources")
    if (not isinstance(sources, list) or len(sources) != len(row["rects"]) or
            not all(isinstance(s, list) and len(s) == 3 and all(type(v) in (int, float) for v in s)
                    for s in sources) or sorted(row["fills"]) != sorted(case.fills) or
            sorted(zip(sources, row["rects"])) != sorted(zip(case.sources, case.panel.fragments[:len(case.sources)]))):
        raise ValueError(f"expected source clips {case.sources} and separate fills {case.fills}")
    return 0


def panels(root, fixtures):
    common.check_reference(root)
    return {n: frame(common.source(f"css/css-break/grid/grid-item-fragmentation-{n:03}.html",
                                   digest, root, fixtures)) for n, digest in PIN.items()}


def native():
    return common.native("grid_line_break_wpt_test", "CGPUI_GRID_LINE_BREAK_RESULT")


def main():
    return common.run(__doc__, PIN, panels, native, compare)


if __name__ == "__main__":
    raise SystemExit(main())
