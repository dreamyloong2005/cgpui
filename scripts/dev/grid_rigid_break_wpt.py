"""Supplemental CSS Break Grid rigid tracks. Outside the css-grid gate."""
import grid_break_wpt as common
from grid_wpt_support.break_descendant_compare import Case, compare
from grid_wpt_support.break_panels import Boxes
from grid_wpt_support.break_tracks import pixels

PIN = {
    14: "2d3fb5f3063e04881342182b09be5836e675f1baf90040cc639bb9d673cbb5ee",
    16: "acc44b4cc270507a7eb31fc5174742495cf36ad1a1f6d9981f8a865c6b8b8243",
    17: "3cc7dfba168fe5d3755a1457887a38547ebcb83dc08f5ce82f9bc099be77d497",
}


def frame(source):
    boxes = Boxes(source)
    [[(host, [(grid, [(item, stack)])])]] = boxes.stack
    if (boxes.matches != ["../../reference/ref-filled-green-100px-square.xht"] or
            host != {"width": "100px", "height": "100px", "position": "relative", "column-gap": "0",
                     "columns": "2", "background": "red"} or
            grid.get("display") != "grid" or item != {"line-height": "0", "background": "green"}):
        raise ValueError("unexpected multicolumn or line host")
    count, page = int(host["columns"]), pixels(host["height"])
    width = pixels(host["width"]) // count
    row = grid.get("grid-template-rows")
    if row in ("minmax(0, auto)", "minmax(0, 1fr)"):
        if grid.keys() != {"display", "height", "grid-template-rows"}:
            raise ValueError("expected a definite Grid height")
        track = 0 if row == "minmax(0, auto)" else 1
        extent = specified = pixels(grid["height"])
    elif grid.keys() == {"display", "grid-template-rows"}:
        specified = 0
        extent = track = pixels(row)
    else:
        raise ValueError("unexpected rigid track")
    if extent != page * count or len(stack) != count + 1:
        raise ValueError("expected one row filling the host and one overflow line")

    clips, lines, rects, fills = [], [], [], []
    y = 0
    for i, (style, children) in enumerate(stack):
        if (children or style.keys() != {"display", "width", "height"} or
                style["display"] != "inline-block" or pixels(style["width"]) != width):
            raise ValueError("expected a transparent full-width atomic inline")
        h = pixels(style["height"])
        if not (0 < h < page if i == 0 else h == page):
            raise ValueError("expected a short first line followed by full-height lines")
        lines.append([0, y, width, h])
        clips.append([0, -1, 0, y, width, h, i, 0])
        # Break §5.3: blank space counts against the used block height.
        # The last line still has a source and a destination, but no ink.
        remaining = max(0, extent - i * page)
        if remaining:
            rects.append([i, i, 0, 0, width, min(h, remaining), 1])
        if h < min(page, remaining):
            fills.append([i, i, h, min(page, remaining) - h, 1])
        y += h
    expected = dict(track=track, specified_height=specified, size=[width, extent], rows=[[0, extent]],
                    item=[0, 0, width, extent], page=page, columns=len(lines), extent=extent,
                    overflow=(len(lines) - 1) * page + lines[-1][-1], lines=lines, clips=clips,
                    rects=rects, fills=fills)
    return Case(expected, width * count, [0, 0, width * count, page, 0], [[0, 0, 100, 100, 1]])


def panels(root, fixtures):
    common.check_reference(root)
    return {n: frame(common.source(f"css/css-break/grid/grid-item-fragmentation-{n:03}.html", sha, root, fixtures))
            for n, sha in PIN.items()}


def native():
    return common.native("grid_rigid_break_wpt_test", "CGPUI_GRID_RIGID_BREAK_RESULT")


def main():
    return common.run(__doc__, PIN, panels, native, compare)


if __name__ == "__main__":
    raise SystemExit(main())
