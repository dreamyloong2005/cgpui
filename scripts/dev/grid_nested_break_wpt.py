"""Supplemental CSS Break Grid nested growth and avoid blocks. Outside the css-grid gate."""
import grid_break_wpt as common
from grid_wpt_support.break_panels import Boxes, Panel, mask
from grid_wpt_support.break_tracks import pixels, project

PIN = {
    18: "9eb9536015fa8132192a784df9b7063da11f21edc309706c8e443c1ebb55bc0b",
    43: "641d5f473c14394bea11659882e06a7bae74377f4a94bde5eee641b8789ae8ba",
}
GRID = {"display": "grid"}
GREEN = {"background": "green"}


def height(style, expected):
    n = pixels(style.get("height", "0px"))
    if style != {**expected, "height": f"{n}px"} or not 0 < n <= 100:
        raise ValueError("expected a positive block fitting a fresh column")
    return n


def lines(items):
    [(inner, [(wrapper, spans)])] = items
    if inner != GRID or wrapper != {"line-height": "0"} or len(spans) != 2 or any(kids for _, kids in spans):
        raise ValueError("expected one nested Grid wrapping two transparent lines")
    return [height(style, {"display": "inline-block", "width": "50px"}) for style, _ in spans]


def blocks(items):
    (first, a), (wrapper, [(middle, b)]), (last, c) = items
    if a or b or c or wrapper:
        raise ValueError("expected a transparent wrapper around the avoid block")
    avoid = {"break-inside": "avoid"}
    return [height(first, GREEN), height(middle, {**GREEN, **avoid}), height(last, {**avoid, "width": "0"})]


def frame(source):
    tree = Boxes(source)
    [[(host, [(grid, items), *overlays])]] = tree.stack
    nested = grid == {**GRID, **GREEN}
    style = {"width": "100px", "height": "100px", "columns": "2", "background": "red"}
    style.update({"column-gap": "0"} if nested else {"gap": "0", "position": "relative"})
    if (tree.matches != ["../../reference/ref-filled-green-100px-square.xht"] or host != style or
            (not nested and grid != GRID) or len(overlays) != int(not nested)):
        raise ValueError("unexpected multicolumn Grid or host overlay")
    heights = lines(items) if nested else blocks(items)
    total = sum(heights)
    boxes = [[0, 0, 0, 50, total]]
    if nested:
        boxes.extend([[1, 0, 0, 50, total], [2, 0, 0, 50, total]])
    clips, fills, rects, owners = [], [], [], []
    source_y = cursor = 0
    for i, h in enumerate(heights):
        if cursor % 100 + h > 100:
            # A gap inside the line stack extends its transparent background;
            # deferring an entire row does not extend the previous item.
            extra = -cursor % 100
            if nested:
                fills.append([i-1, cursor // 100, cursor % 100, extra])
            cursor += extra
        width = 0 if not nested and i == 2 else 50
        bounds = [0, source_y, width, h]
        boxes.append([3 if nested else 1, *bounds])
        if not nested and i == 1:
            boxes.append([2, *bounds])
        owner = [0, 0] if nested else [i, -1]
        clips.append([*owner, *bounds, *divmod(cursor, 100)])
        if not nested and width:
            owners.append(i)
            rects.append(next(project(0, width, cursor, h)))
        cursor += h
        source_y += h
    if nested:
        rects = list(project(0, 50, 0, cursor))
        owners = [-1] * len(rects)
    expected = dict(columns=(cursor + 99) // 100, extent=cursor, overflow=cursor,
                    rows=[total] if nested else heights, boxes=boxes, clips=clips, fills=fills)
    return expected, Panel(2, [], [mask(*box) for box in overlays], rects), owners


def panels(root, fixtures):
    common.check_reference(root)
    return {n: frame(common.source(f"css/css-break/grid/grid-item-fragmentation-{n:03}.html",
                                   digest, root, fixtures)) for n, digest in PIN.items()}


def numeric(value):
    return type(value) in (int, float) or (isinstance(value, list) and all(map(numeric, value)))


def compare(case, row):
    expected, panel, owners = case
    for name, value in expected.items():
        if not numeric(row.get(name)) or row[name] != value:
            raise ValueError(f"expected {name} {value}")
    if not isinstance(row.get("rects"), list) or any(
            not isinstance(r, list) or len(r) != 6 or type(r[0]) is not int for r in row["rects"]):
        raise ValueError("invalid nested Grid paint")
    # The zero-width final item can occupy a third (overflow) column,
    # checked above. No ink can escape the two visible columns.
    paints = dict(columns=panel.columns, forced=[], rects=[r[1:] for r in row["rects"]])
    missing = common.compare(panel, paints)
    if not missing and (paints["rects"] != panel.fragments or [r[0] for r in row["rects"]] != owners):
        raise ValueError("wrong paint order or owner")
    return missing


def native():
    return common.native("grid_nested_break_wpt_test", "CGPUI_GRID_NESTED_BREAK_RESULT")


def main():
    return common.run(__doc__, PIN, panels, native, compare)


if __name__ == "__main__":
    raise SystemExit(main())
