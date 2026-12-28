"""Supplemental CSS Break Grid items with coincident lines, outside the css-grid gate."""
import grid_break_wpt as common
from grid_wpt_support.break_descendant_compare import Case, compare
from grid_wpt_support.break_panels import Boxes
from grid_wpt_support.break_tracks import pixels

PIN = {
    8: "155f23f84564a57b4bafee90bf6a335b39649b0641d6fc0703fb7b41f40d8d4b",
    9: "ffa12950cc5b911af2e263aa064f311bdff18747c5a11d3ec16ce594ade6a530",
}


def frame(source):
    boxes = Boxes(source)
    [[(host, [(grid, [(item, stack), (overlay, descendants)])])]] = boxes.stack
    if (boxes.matches != ["../../reference/ref-filled-green-100px-square.xht"] or
            host != {"width": "100px", "height": "100px", "column-fill": "auto", "gap": "0", "columns": "2"} or
            grid.keys() != {"display", "position", "background", "grid-template"} or
            grid["display"] != "grid" or grid["position"] != "relative" or grid["background"] != "red" or
            item != {"background": "green"}):
        raise ValueError("unexpected multicolumn Grid or in-flow item")

    columns = int(host["columns"])
    width, page = pixels(host["width"]) // columns, pixels(host["height"])
    first, second, separator, column = grid["grid-template"].split()
    last = pixels(second)
    if (separator != "/" or column != "auto" or not 0 < last <= page or descendants or
            overlay != {"position": "absolute", "top": "0", "left": "0", "width": f"{width}px",
                        "height": second, "grid-row-start": "2", "grid-row-end": "2", "background": "green"}):
        raise ValueError("expected coincident second lines and a full-row positioned box")

    clips, fills, rects, children = [], [], [], []

    def piece(owner, source_y, col, offset, height):
        rects.append([len(clips), col, 0, offset, width, height, 1])
        clips.append([owner, -1, 0, source_y, width, height, col, offset])

    if first == "auto":
        heights = []
        for block, nested in stack:
            if nested or block.keys() != {"break-inside", "height"} or block["break-inside"] != "avoid":
                raise ValueError("expected unbreakable blocks")
            heights.append(pixels(block["height"]))
        a, b = heights
        if not 0 < a < page < a + b or b + last != page:
            raise ValueError("expected one avoid block per column followed by the last track")
        children = [[0, 0, width, a], [0, a, width, b]]
        row, extra = a + b, page - a
        piece(0, 0, 0, 0, a)
        fills.append([0, 0, a, extra, 1])
        piece(0, a, 1, 0, b)
    else:
        row, extra = pixels(first), 0
        if stack or row != page or last != page:
            raise ValueError("expected one fixed row per column")
        piece(0, 0, 0, 0, row)

    # Grid §8.3.1 drops the coincident end. The surviving start is the
    # second line, shifted by the first row's growth only at destination.
    col, offset = divmod(row + extra, page)
    piece(1, row, col, offset, last)
    size = row + last
    expected = dict(page=page, columns=columns, size=[width, size], background=0,
                    rows=[[0, row], [row, last]], extent=size + extra, overflow=size + extra,
                    items=[[0, 0, 0, width, row], [1, 0, row, width, last]], children=children,
                    clips=clips, fills=fills, rects=rects)
    return Case(expected, width * columns, [0, 0, width * columns, page, 0], [[0, 0, 100, 100, 1]])


def panels(root, fixtures):
    common.check_reference(root)
    return {n: frame(common.source(f"css/css-break/grid/grid-item-{n:03}.html", digest, root, fixtures))
            for n, digest in PIN.items()}


def native():
    return common.native("grid_coincident_break_wpt_test", "CGPUI_GRID_COINCIDENT_BREAK_RESULT")


def main():
    return common.run(__doc__, PIN, panels, native, compare)


if __name__ == "__main__":
    raise SystemExit(main())
