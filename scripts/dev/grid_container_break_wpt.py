"""Supplemental CSS Break Grid container paint. Outside the css-grid gate."""
from typing import NamedTuple

import grid_break_wpt as common
from grid_wpt_support.break_panels import Boxes, Panel, mask
from grid_wpt_support.break_tracks import forced, pixels, project

PIN = {
    1: "7c7bcb1ca2252f73c1b86d12b079942768e34e13f973c63bc3538031653d84b5",
    2: "758125d21f1499c8c682d162c12eb8d43c7e171f7a6da6c698bc80d781b3d8f9",
    3: "dcafbd7efb546414e1e7734e5efe772dc542686fec20b9ceb47efa14df954e9f",
    4: "1827d22476e269758b7e9a5569feb942bb87dd6476193c9945d811f927175081",
    5: "58cd3a129f4abe440add5101919132c400ebb64532de611c7054476908f16c31",
    10: "e5ebad75b5a28d8385e91db652a309dc970c667e5c0dd2108479d78b0c7e24f7",
    11: "fdbf39bcbc698b24bb1411a338953fd703733cc6a1af3d2e534f3141d7480e29",
}


class Container(NamedTuple):
    panel: Panel
    blocks: list
    rows: int
    avoid: bool
    deferred: bool


def block(style, children):
    # A 50px transparent wrapper can paint a 100px-tall overflowing
    # child. The next box starts after the wrapper, not after that ink.
    height = pixels(style["height"])
    if children:
        [(style, grandchildren)] = children
        if grandchildren:
            raise ValueError("unexpected nested block")
    if style.get("background") != "green":
        raise ValueError("unexpected host block paint")
    return height, pixels(style["height"])


def frame(source):
    boxes = Boxes(source)
    [[(host, contents)]] = boxes.stack
    if (boxes.matches != ["../../reference/ref-filled-green-100px-square.xht"] or
            host.get("column-gap", host.get("gap")) != "0" or host["background"] != "red" or
            host["height"] != "100px" or host["width"] != "100px" or host["columns"] not in ("2", "4") or
            host.get("column-fill", "balance") not in ("auto", "balance")):
        raise ValueError("unexpected container host")
    columns = int(host["columns"])
    width = 100 // columns
    [(grid, items)] = [box for box in contents if box[0].get("display") == "grid"]
    if grid.get("background") != "green" or (items and
            (grid.get("grid-template-columns") != "auto auto" or len(items) != 2 or
             any(children or style.keys() - {"break-before", "break-after"} for style, children in items))):
        raise ValueError("expected green Grid with no item backgrounds")
    rows = int(bool(items) or "grid-template-rows" in grid)
    extent = pixels(grid.get("height") or grid["grid-template-rows"])
    # Here 0 and 1 are the container's leading and trailing boundaries,
    # distinct even when the Grid has zero tracks.
    edges = [i for i, edge in enumerate(("before", "after")) if forced((grid, items), edge)]
    avoid = grid.get("break-inside") == "avoid"
    deferred = False
    masks, blocks, background = [], [], []
    top = 0
    for style, children in contents:
        if style.get("position") == "absolute":
            masks.append(mask(style, children))
        elif style is grid:
            if 0 in edges:
                top += -top % 100
            deferred = avoid and top % 100 + extent > 100
            if deferred:
                top += -top % 100
            background.extend(project(0, width, top, extent))
            top += extent
            if 1 in edges:
                top += -top % 100
        else:
            height, paint = block(style, children)
            if top % 100 + height > 100:
                top += -top % 100
            blocks.extend(project(0, width, top, paint))
            top += height
    return Container(Panel(columns, edges, masks, background + blocks), blocks, rows, avoid, deferred)


def panels(root, fixtures):
    common.check_reference(root)
    return {n: frame(common.source(f"css/css-break/grid/grid-container-fragmentation-{n:03}.html",
                                   digest, root, fixtures)) for n, digest in PIN.items()}


def compare(case, row):
    if (type(row.get("rows")) is not int or row["rows"] != case.rows or
            row.get("avoid") is not case.avoid or row.get("deferred") is not case.deferred):
        raise ValueError(f"expected {case.rows} rows, avoid={case.avoid}, deferred={case.deferred}")
    if row.get("blocks") != case.blocks or not isinstance(row.get("rects"), list) or not row["rects"]:
        raise ValueError(f"expected Grid background and host block paint {case.blocks}")
    return common.compare(case.panel, dict(row, rects=row["rects"] + row["blocks"]))


def native():
    return common.native("grid_container_break_wpt_test", "CGPUI_GRID_CONTAINER_BREAK_RESULT")


def main():
    return common.run(__doc__, PIN, panels, native, compare)


if __name__ == "__main__":
    raise SystemExit(main())
