"""Supplemental CSS Break Grid line growth and half-pixel tracks. Outside the css-grid gate."""
from fractions import Fraction
import re

import grid_break_wpt as common
from grid_wpt_support.break_panels import Boxes
from grid_wpt_support.break_tracks import pixels, project
from grid_wpt_support.break_wrap_compare import compare

PIN = {
    20: "34ead257936c498442792a9a733cc798a37302f5ffffef2872c9e67191c49856",
    22: "bb3164b682984903d6660c5d674e46d181b626adaaccc54ab664b42ae1ab9a16",
}
GREEN = {"background": "green"}


def width(css):
    if not re.fullmatch(r"[0-9]+(?:\.5)?px", css):
        raise ValueError("expected integer or half-pixel width")
    return Fraction(css[:-2])


def line_heights(box, unit):
    style, children = box
    if style != {**GREEN, "line-height": "0"} or len(children) < 2:
        raise ValueError("expected a green atomic line wrapper")
    heights = []
    for line, nested in children:
        if (nested or line.keys() != {"display", "width", "height"} or
                line["display"] != "inline-block" or width(line["width"]) != unit):
            raise ValueError("expected a full-track inline-block")
        heights.append(pixels(line["height"]))
    if any(not 0 < h <= 100 for h in heights):
        raise ValueError("expected a line to fit on a fresh column")
    return heights


def frame(source):
    boxes = Boxes(source)
    [[(host, [(grid, children)])]] = boxes.stack
    if (boxes.matches != ["../../reference/ref-filled-green-100px-square.xht"] or
            grid.get("display") != "grid" or
            grid.keys() - {"display", "grid-template-columns", "grid-template-rows"}):
        raise ValueError("unexpected line growth Grid")
    *auto, fixed = grid["grid-template-rows"].split()
    tracks = [width(s) for s in grid.get("grid-template-columns", "25px").split()]
    columns = int(host["columns"])
    peer = len(tracks) == 2
    panel = {"width": "100px", "height": "100px", "columns": "4", "column-gap": "0", "background": "red"}
    if not peer:
        panel["orphans"] = "1"
    if (host != panel or len(tracks) not in (1, 2) or min(tracks) <= 0 or sum(tracks) * columns != 100 or
            auto != ["auto"] * (1 if peer else 2) or len(children) != len(auto) + 1 + peer or
            (peer and children[0] != (GREEN, []))):
        raise ValueError("unexpected multicolumn host or tracks")
    last = {**GREEN, "grid-column": "1 / span 2"} if peer else GREEN
    if children[-1] != (last, []) or pixels(fixed) <= 100:
        raise ValueError("expected an oversized fixed final row")
    rows, items, lines, rects, fills = [], [], [], [], []
    source_y = cursor = 0
    for box in children[int(peer):-1]:
        heights = line_heights(box, tracks[-1])
        size = sum(heights)
        rows.append(size)
        start = cursor
        if peer:
            # The empty peer has one continuous source. Its extensions
            # belong to its final clip, not to the neighboring line box.
            items.append([0, source_y, tracks[0], size])
            y = source_y
            for r in project(0, tracks[0], start, size):
                rects.append([0, y, *r])
                y += r[4]
            anchor = rects[-1][1]
        i = len(items)
        x, w = sum(tracks[:-1]), tracks[-1]
        items.append([x, source_y, w, size])
        for n, h in enumerate(heights):
            if cursor % 100 + h > 100:
                if cursor == start:
                    raise ValueError("expected the leading line to fit")
                extra = -cursor % 100
                fills.append([i, rects[-1][1], *next(project(x, w, cursor, extra))])
                cursor += extra
            elif n and cursor % 100:
                raise ValueError("expected one line per column")
            lines.append([i, x, source_y, w, h])
            rects.append([i, source_y, *next(project(x, w, cursor, h))])
            source_y += h
            cursor += h
        if peer:
            fills.extend([0, anchor, *r] for r in project(0, tracks[0], start + size, cursor - start - size))
    # The remaining space is used by the following oversized track.
    # Its source begins after the continuous rows, not their extensions.
    size = pixels(fixed)
    rows.append(size)
    index = len(items)
    items.append([0, source_y, sum(tracks), size])
    for r in project(0, sum(tracks), cursor, size):
        rects.append([index, source_y, *r])
        source_y += r[4]
    return dict(columns=columns, orphans=int(host.get("orphans", 2)), widows=2,
                extent=cursor + size, overflow=cursor + size, tracks=tracks,
                rows=rows, items=items, lines=lines, rects=rects, fills=fills)


def panels(root, fixtures):
    common.check_reference(root)
    return {n: frame(common.source(f"css/css-break/grid/grid-item-fragmentation-{n:03}.html",
                                   digest, root, fixtures)) for n, digest in PIN.items()}


def native():
    return common.native("grid_wrap_break_wpt_test", "CGPUI_GRID_WRAP_BREAK_RESULT")


def main():
    return common.run(__doc__, PIN, panels, native, compare)


if __name__ == "__main__":
    raise SystemExit(main())
