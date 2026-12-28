"""Supplemental CSS Break Grid forced overflow and skipped fragmentainer. Outside the css-grid gate."""
import grid_break_wpt as common
from grid_wpt_support.break_descendant_compare import Case, compare
from grid_wpt_support.break_panels import Boxes
from grid_wpt_support.break_tracks import pixels

PIN = {
    39: "3dd70a843918e68518eaa08113c810a7c17c5245dc03e222efb10e92504a4352",
    0: "4f15291fc8dcaaa546ca9c4ada21a9943e264c12d017ceaee480569608ef058b",
}
FILES = {39: "grid-item-fragmentation-039.html", 0: "grid-item-skipped-fragmentainer.html"}
BASE = {"column-gap": "0", "background": "red"}


def green(style, *, force=False):
    height = pixels(style.get("height", "0px"))
    expected = {"height": f"{height}px", "background": "green"}
    if force:
        expected["break-after"] = "column"
    if style != expected or not height:
        raise ValueError("expected a definite green item with the source's column break")
    return height


def frame(source):
    tree = Boxes(source)
    [[(host, [(grid, [(first, children), (last, nested)])])]] = tree.stack
    if tree.matches != ["../../reference/ref-filled-green-100px-square.xht"] or nested:
        raise ValueError("unexpected reference or second item")
    second = green(last)
    if host == {**BASE, "position": "relative", "width": "50px", "columns": "1"}:
        if grid != {"display": "grid"} or children:
            raise ValueError("expected automatic rows in a balanced host")
        # A forced break separates these runs even with one requested
        # column. The overflow column is outside the red backdrop.
        track = box = ink = green(first, force=True)
        page = max(track, second)
        if page != 100:
            raise ValueError("unsupported reference scale")
        forced, contained = [1], False
    elif host == {**BASE, "columns": "2", "column-fill": "auto", "width": "100px", "height": "100px"}:
        if (grid.keys() != {"display", "grid-template-rows"} or grid["display"] != "grid" or
                first.keys() != {"contain", "height"} or first["contain"] != "size"):
            raise ValueError("expected a size-contained item in fixed rows")
        [(block, descendants)] = children
        ink, box = green(block), pixels(first["height"])
        track, final = map(pixels, grid["grid-template-rows"].split())
        page = pixels(host["height"])
        if descendants or not (ink == page == final == second < track < box < 2 * page):
            raise ValueError("expected one oversized monolith with a single column of ink")
        # The first item's overflow is transparent and independent of
        # the next row. Keep its full source and the row's original y,
        # but place the next item in the first available fresh column.
        forced, contained = [], True
    else:
        raise ValueError("unexpected multicolumn host")

    host_width = pixels(host["width"])
    width = host_width // int(host["columns"])
    child = [0, 0, width, ink] if contained else []
    items = [[0, 0, width, box], [0, track, width, second]]
    clips = [[i, *bounds, i, 0] for i, bounds in enumerate(items)]
    rects = [[i, i, 0, 0, width, h, 1] for i, h in enumerate((ink, second))]
    extent = page + second
    expected = dict(page=page, columns=len(clips), extent=extent, overflow=max(extent, box),
                    size=[width, track + second], rows=[track, second], forced=forced,
                    items=items, child=child, contained=int(contained), clips=clips, fills=[], rects=rects)
    return Case(expected, host_width, [0, 0, host_width, page, 0], [[0, 0, 100, 100, 1]])


def panels(root, fixtures):
    common.check_reference(root)
    return {n: frame(common.source("css/css-break/grid/" + FILES[n], digest, root, fixtures))
            for n, digest in PIN.items()}


def native():
    return common.native("grid_column_break_wpt_test", "CGPUI_GRID_COLUMN_BREAK_RESULT")


def main():
    return common.run(__doc__, PIN, panels, native, compare)


if __name__ == "__main__":
    raise SystemExit(main())
