"""Supplemental CSS Break Grid avoidance and atomic lines. Outside the css-grid gate."""
from typing import NamedTuple

import grid_break_wpt as common
from grid_wpt_support.break_panels import Boxes, Panel, mask
from grid_wpt_support.break_tracks import pixels, project

PIN = {
    35: "411ac9f0eabe7e223987cf7e1b2da6824b60b4550c673c061fafd1963ab76217",
    36: "9fd88b6544e04d2396259785d6f4bd52cdf851ab9420ed996fe44ddf8da9cfce",
    37: "2ebdfe7bbd230a745a5ab3238bf4a3e53e0af9b3421141cb6703b86bd8db8cea",
    38: "1b654829bd5411b9ba1de159c61fb8eabf58636b8c417c6e6f52b55af6f7e981",
}


class Spans(Boxes):
    def handle_starttag(self, tag, attrs):
        super().handle_starttag("div" if tag == "span" else tag, attrs)
        if tag == "span":
            self.stack[-2][-1][0]["tag"] = tag

    def handle_endtag(self, tag):
        super().handle_endtag("div" if tag == "span" else tag)


class Avoidance(NamedTuple):
    panel: Panel
    avoid: list
    extent: int
    items: list
    spans: list
    clips: list


def lines(children, width, green):
    heights = []
    for style, nested in children:
        if (nested or style.get("tag") != "span" or style.get("display") != "inline-block" or
                style.get("background") != ("green" if green else None) or
                style["width"] not in (f"{width}px", "100%") or
                style.keys() - {"display", "tag", "width", "height", "background"}):
            raise ValueError("expected full-width span")
        heights.append(pixels(style["height"]))
    return heights


def frame(source):
    boxes = Spans(source)
    [[(host, contents)]] = boxes.stack
    [(grid, items), overlay] = contents
    if (boxes.matches != ["../../reference/ref-filled-green-100px-square.xht"] or
            host["width"] != "100px" or host["height"] != "100px" or host["background"] != "red" or
            host["columns"] not in ("2", "4") or host.get("column-gap", host.get("gap")) != "0" or
            host["column-fill"] != "auto" or grid["display"] != "grid" or
            any(children for _, children in items[:-1])):
        raise ValueError("unexpected avoidance panel")
    columns = int(host["columns"])
    width = 100 // columns
    first, *middle, (wrapper, children) = items
    if first[0].get("background") != "green":
        raise ValueError("expected first item background")
    height = pixels(first[0]["height"])
    bounds, spans, clips, rects = [], [], [], []

    def item(w, source_y, dest_y, h, painted=True):
        index = len(bounds)
        bounds.append([0, source_y, w, h])
        for rect in project(0, w, dest_y, h):
            clips.append([index, 0, source_y, w, rect[4], rect[0], rect[2]])
            if painted:
                rects.append(rect)
            source_y += rect[4]

    item(width, 0, 0, height)
    if len(children) == 2:
        # CSS Break §4.4 drops the line-count constraint before the
        # avoided row boundary. Only the individual spans paint green.
        peer = "grid-template-columns" in grid
        if (grid.get("orphans") != "2" or grid.get("widows") != "2" or grid.get("line-height") != "0" or
                len(middle) != int(peer) or items[1][0] != {"break-before": "avoid"} or
                (peer and (grid["grid-template-columns"] != "0% 100%" or wrapper or
                           first[0].get("grid-column") != "1 / span 2"))):
            raise ValueError("expected transparent two-line wrapper and avoided boundary")
        avoid = [1]
        head, tail = lines(children, width, True)
        if height + head != 100 or not 0 < tail <= 100:
            raise ValueError("expected a line at the column edge")
        if peer:
            item(0, height, height, head + tail, False)
        item(width, height, height, head + tail, False)
        spans = [[0, height, width, head], [0, height + head, width, tail]]
        for x, y, w, h in spans:
            rects.extend(project(x, w, y, h))
        extent = height + head + tail
    else:
        [(block, _)] = middle
        if (wrapper != {"background": "green", "line-height": "0", "break-before": "avoid"} or
                block.get("background") != "green"):
            raise ValueError("expected single-line avoidance")
        avoid = [2]
        middle_height = pixels(block["height"])
        [tail] = lines(children, width, False)
        # Move a fitting pair to a fresh column. An oversized preceding
        # block can instead use the remainder, then the atomic line moves.
        start = height
        if middle_height + tail <= 100 and start % 100 + middle_height + tail > 100:
            start += -start % 100
        item(width, height, start, middle_height)
        start += middle_height
        if start % 100 + tail > 100:
            start += -start % 100
        item(width, height + middle_height, start, tail)
        spans = [[0, height + middle_height, width, tail]]
        extent = start + tail
    return Avoidance(Panel(columns, [], [mask(*overlay)], rects), avoid, extent, bounds, spans, clips)


def compare(case, row):
    missing = common.compare(case.panel, row)
    if missing:
        return missing
    if (row.get("avoid") != case.avoid or not all(type(i) is int for i in row["avoid"]) or
            row.get("extent") != case.extent):
        raise ValueError(f"expected avoid lines {case.avoid} and extent {case.extent}")
    for name, expected in (("items", case.items), ("spans", case.spans), ("clips", case.clips)):
        actual = row.get(name)
        if (not isinstance(actual, list) or not all(isinstance(a, list) and
                all(type(v) in (int, float) for v in a) for a in actual) or
                (sorted(actual) != sorted(expected) if name == "clips" else actual != expected)):
            raise ValueError(f"expected {name} {expected}")
    return 0


def panels(root, fixtures):
    common.check_reference(root)
    return {n: frame(common.source(f"css/css-break/grid/grid-item-fragmentation-{n:03}.html",
                                   digest, root, fixtures)) for n, digest in PIN.items()}


def native():
    return common.native("grid_avoid_break_wpt_test", "CGPUI_GRID_AVOID_BREAK_RESULT")


def main():
    return common.run(__doc__, PIN, panels, native, compare)


if __name__ == "__main__":
    raise SystemExit(main())
