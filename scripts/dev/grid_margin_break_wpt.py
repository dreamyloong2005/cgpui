"""Supplemental tentative CSS Break 027: negative margins at Grid row starts. Outside the css-grid gate."""
import grid_break_wpt as common
from grid_wpt_support.break_panels import Boxes, Panel
from grid_wpt_support.break_tracks import pixels

PIN = {27: "4d654088b9bd7ef894e393030d478c1443b13d0ccfd40d57ddb743d3240e17c1"}


def frame(source):
    tree = Boxes(source)
    [[(backdrop, [(host, [(grid, items)])])]] = tree.stack
    (wrapper, [(block, children)]), (item, siblings) = items
    if (tree.matches != ["../../reference/ref-filled-green-100px-square.xht"] or
            backdrop != {"width": "100px", "height": "100px", "background": "red", "display": "flow-root"} or
            wrapper or children or siblings):
        raise ValueError("unexpected reference, red backdrop or wrapper")
    top = pixels(host.get("margin-top", "0px"))
    page = pixels(host.get("height", "0px"))
    if (top + page != 100 or not 0 < top < page or host != {
            "margin-top": f"{top}px", "height": f"{page}px", "columns": "2", "column-gap": "0"}):
        raise ValueError("expected a two-column host offset below the panel top")
    width = pixels(backdrop["width"]) // int(host["columns"])
    if grid != {"display": "grid", "grid-template": f"{page}px {page}px / {width}px"}:
        raise ValueError("expected one fixed row per column")
    if block != item or block != {"background": "green", "margin-top": f"-{top}px", "height": "100px"}:
        raise ValueError("expected equal negative margins on a block and a Grid item")

    # Both margin boxes occupy exactly one row. The signed leading
    # overflow belongs to that row; it never advances to a previous page.
    h = pixels(block["height"])
    rows = [[0, page], [page, page]]
    boxes = [[0, 0, 0, width, page], [-top, 0, 0, width, page], [-top, 0, page, width, page]]
    clips = [[i, 0, y - top, width, h, i, -top] for i, (y, _) in enumerate(rows)]
    expected = dict(page=page, columns=len(rows), size=[width, 2 * page], extent=2 * page,
                    overflow=2 * page, rows=rows, boxes=boxes, clips=clips)
    return top, expected, Panel(2, [], [], [[i, 0, 0, width, h] for i in range(2)])


def panels(root, fixtures):
    common.check_reference(root)
    return {n: frame(common.source(f"css/css-break/grid/grid-item-fragmentation-{n:03}.tentative.html",
                                   digest, root, fixtures)) for n, digest in PIN.items()}


def numeric(value):
    return type(value) in (int, float) or (isinstance(value, list) and all(map(numeric, value)))


def compare(case, row):
    top, expected, panel = case
    if row.get("tentative") is not True:
        raise ValueError("missing tentative marker")
    if not isinstance(row.get("rects"), list):
        raise ValueError("missing margin paint")
    owners, rects = [], []
    for rect in row["rects"]:
        if (not isinstance(rect, list) or len(rect) != 6 or type(rect[0]) is not int or
                any(type(v) not in (int, float) for v in rect)):
            raise ValueError("invalid margin paint")
        owner, page, x, y, w, h = rect
        owners.append(owner)
        # The host translates real local coordinates; no mask covers
        # the leading strip. A clipped-off margin leaves 10px of red.
        rects.append([page, x, y + top, w, h])
    missing = common.compare(panel, dict(columns=row.get("columns"), forced=[], rects=rects))
    if missing:
        return missing
    if owners != [0, 1] or rects != panel.fragments:
        raise ValueError("wrong negative margin owner or order")
    for key, value in expected.items():
        if not numeric(row.get(key)) or row[key] != value:
            raise ValueError(f"expected {key} {value}")
    return 0


def native():
    return common.native("grid_margin_break_wpt_test", "CGPUI_GRID_MARGIN_BREAK_RESULT")


def main():
    return common.run(__doc__, PIN, panels, native, compare)


if __name__ == "__main__":
    raise SystemExit(main())
