"""Supplemental CSS Break Grid inside a clipped ancestor. Outside the css-grid gate."""
import grid_break_wpt as common
from grid_wpt_support.break_clip_geometry import Block, Case, Host, compare, measure
from grid_wpt_support.break_panels import Boxes
from grid_wpt_support.break_tracks import pixels

PIN = {7: "477ec4efa931f9ddc27b613108ce1640b5becf11cf36b6a4961c4bbd123deed2"}


def frame(source):
    boxes = Boxes(source)
    [[(host, [(wrapper, [(grid, items)])])]] = boxes.stack
    if (boxes.matches != ["../../reference/ref-filled-green-100px-square.xht"] or
            host != {"columns": "5", "column-gap": "20px", "column-rule": "20px solid green",
                     "column-fill": "auto", "width": "180px", "height": "100px"} or
            wrapper.keys() != {"overflow", "height"} or wrapper["overflow"] != "clip" or
            grid != {"display": "grid"} or len(items) != 3):
        raise ValueError("expected a clipped wrapper around an auto-height Grid")
    page, gap = pixels(host["height"]), pixels(host["column-gap"])
    count = int(host["columns"])
    width = (pixels(host["width"]) - (count - 1) * gap) // count
    limit = pixels(wrapper["height"])
    blocks, colors = [], []
    for i, (style, nested) in enumerate(items):
        force = i == len(items) - 1
        required = {"height", "background", "break-before"} if force else {"height", "background"}
        if (nested or style.keys() != required or
                style.get("break-before", "column") != "column" or style["background"] not in ("green", "red")):
            raise ValueError("unexpected Grid item or break")
        h = pixels(style["height"])
        if not h:
            raise ValueError("expected a positive block size")
        colors.append(int(style["background"] == "green"))
        blocks.append(Block(width, h, False, force, [(width, colors[-1])]))

    # Apply the wrapper clip in destination space, *after* laying out all
    # three rows and taking forced breaks. Unlike Grid max-height in 008,
    # this does not change continuous size or intrinsic fragmented extent.
    panel = Host(width, page, gap, False, 0, [])
    full = measure(panel, blocks, height=None, cap=None, center=False, clip_x=False, clip_y=False).expected
    if not 0 < limit < full["overflow"]:
        raise ValueError("expected overflow past the wrapper")
    clips, rects = [], []
    for i, x, y, w, h, col, at in full["clips"]:
        visible = min(h, limit - col * page - at)
        if visible > 0:
            clips.append([i, x, y, w, visible, col, at])
            rects.append([col, x, at, w, visible, colors[i]])
    return Case(panel, dict(full, clip_extent=limit, colors=colors, overflow=limit,
                            columns=(limit + page - 1) // page, clips=clips, rects=rects))


def panels(root, fixtures):
    common.check_reference(root)
    return {n: frame(common.source(f"css/css-break/grid/grid-container-fragmentation-{n:03}.html",
                                   digest, root, fixtures)) for n, digest in PIN.items()}


def native():
    return common.native("grid_host_break_wpt_test", "CGPUI_GRID_HOST_BREAK_RESULT")


def main():
    return common.run(__doc__, PIN, panels, native, compare)


if __name__ == "__main__":
    raise SystemExit(main())
