"""Supplemental CSS Break Grid parallel overflow. Outside the css-grid gate."""
import re

import grid_break_wpt as common
from grid_wpt_support.break_clip_geometry import Case, Host, compare
from grid_wpt_support.break_panels import Boxes
from grid_wpt_support.break_tracks import pixels

FILES = {1: "grid-item-infinite-expansion.html", 2: "grid-item-overflow-001.html"}
PIN = {
    1: "72f040f6fab7dc312a2f39c61812268cfc8e2359d328d4ee417a7d847db74b3b",
    2: "0f3e45e57eb71e72405afe511cad14c768245cc4840efbaabe0951d710aa9439",
}


def balance(host, item, children):
    [(block, nested)] = children
    percent = re.fullmatch(r"([1-9][0-9]*)%", block.get("height", ""))
    if (host != {"columns": "2", "gap": "0", "width": "100px", "background": "red"} or nested or
            item.keys() != {"min-height"} or block.keys() != {"height", "background"} or
            block["background"] != "green" or not percent):
        raise ValueError("expected a balanced host with one percentage block")
    count, pct = int(host["columns"]), int(percent[1])
    width = pixels(host["width"]) // count
    # Intrinsic sizing sees an empty percentage block. Resolve its height
    # against the stretched item once; visible overflow does not re-size it.
    used = pixels(item["min-height"])
    overflow, remainder = divmod(used * pct, 100)
    page, extra = divmod(overflow, count)
    if not 0 < used < overflow or remainder or extra or used > page:
        raise ValueError("expected integral balanced columns and parallel overflow")
    clips = [[0, 0, i * page, width, page, i, 0] for i in range(count)]
    return dict(size=[width, used], page=page, columns=count, limits=[used, -1], percent=pct,
                extent=used, overflow=overflow, rows=[used], sibling=[], clips=clips,
                items=[[0, 0, width, used], [0, 0, width, overflow]],
                rects=[[i, 0, 0, width, page, 1] for i in range(count)])


def sequential(host, item, children, following):
    [(sibling, nested)] = following
    if (host != {"columns": "2", "column-fill": "auto"} or item.keys() != {"width", "max-height"} or
            len(children) != 2 or nested or sibling.keys() != {"width", "height", "position", "background"} or
            sibling["position"] != "relative" or sibling["background"] != "green" or sibling["width"] != item["width"]):
        raise ValueError("expected an in-flow positioned sibling following the Grid")
    # The host specifies neither width nor height. Project the painted
    # strip of its first column; no inter-column gap enters this panel.
    width, used = pixels(item["width"]), pixels(item["max-height"])
    y, items, rects = 0, [[0, 0, width, used]], []
    for (style, contents), color in zip(children, ("green", "red"), strict=True):
        if contents or style.keys() != {"height", "background"} or style["background"] != color:
            raise ValueError("unexpected overflowing block")
        h = pixels(style["height"])
        if not h:
            raise ValueError("expected positive block heights")
        items.append([0, y, width, h])
        rects.append([0, 0, y, width, h, int(color == "green")])
        y += h
    after = [0, used, width, pixels(sibling["height"])]
    page = max(y, used + after[3])
    if not width or not 0 < used < y or not after[3]:
        raise ValueError("expected visible overflow and a nonempty sibling")
    return dict(size=[width, used], page=page, columns=1, limits=[0, used], percent=0,
                extent=used, overflow=y, rows=[used], sibling=after, clips=[[0, 0, 0, width, y, 0, 0]],
                items=items, rects=rects + [[0, *after, 1]])


def frame(source):
    boxes = Boxes(source)
    [[(host, [(grid, [(item, children)]), *following])]] = boxes.stack
    if boxes.matches != ["../../reference/ref-filled-green-100px-square.xht"] or grid != {"display": "grid"}:
        raise ValueError("unexpected Grid or reference")
    row = sequential(host, item, children, following) if following else balance(host, item, children)
    return Case(Host(row["size"][0], row["page"], 0, False, 0, []), row)


def panels(root, fixtures):
    common.check_reference(root)
    return {n: frame(common.source(f"css/css-break/grid/{FILES[n]}", digest, root, fixtures))
            for n, digest in PIN.items()}


def native():
    return common.native("grid_parallel_break_wpt_test", "CGPUI_GRID_PARALLEL_BREAK_RESULT")


def main():
    return common.run(__doc__, PIN, panels, native, compare)


if __name__ == "__main__":
    raise SystemExit(main())
