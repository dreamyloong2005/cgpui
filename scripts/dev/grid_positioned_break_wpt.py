"""Supplemental CSS Break Grid positioned items. Outside the css-grid gate."""
import grid_break_wpt as common
from grid_wpt_support.break_panels import Boxes
from grid_wpt_support.break_positioned_compare import compare
from grid_wpt_support.break_positioned_geometry import Block, Item, measure
from grid_wpt_support.break_tracks import pixels

PIN = {
    1: "8a5f958a66a3d2f06d85d7c8b7c770fc58bc84c37df5298a497158044665ce1b",
    2: "02f1df50d1edebe441c931be9230609fe2c1dd82c646aad71cd9a61e75d326e7",
    3: "95721e0d24d87ff7be052835503ead61ddf3e4cba3b63374446ddbcdd53632fb",
    4: "45835f3bad4254441335431057f64a1966aea274f935d0dd801d03d45809fe78",
    5: "e3db564e3c5a82d848b5f7dddb396903e0c7bfbf176ec8a5200381d4894eb7e0",
    8: "0efb8f841e23cbfa4bca0684842e6f6ca5b0b47404b2db631c9c2604c649804d",
    9: "54616b2e0626c7239fef540f2a280114b955fd35282a8aa2f8f98fde7d6be29c",
    10: "f1810cd8fea62af4c70113034bbe29541159728037bc0e1a2dc13ba627654460",
    11: "89f54f5ef45067e2b1afee8650096595c811a5298db0315624167739c72e464e",
}


def block(style, width):
    colors = {"red": 0, "green": 1, "white": 2, None: None}
    if style.get("background") not in colors or style.get("break-inside", "avoid") != "avoid":
        raise ValueError("unexpected block paint or break")
    return Block(pixels(style.get("width", f"{width}px")), pixels(style.get("height", "0px")),
                 colors[style.get("background")], "break-inside" in style)


def item(style, children, width, align):
    if (style.keys() - {"width", "height", "background", "position", "grid-row-start",
                       "grid-row-end", "align-self", "break-before", "bottom"} or
            style.get("position", "absolute") != "absolute" or style.get("break-before", "column") != "column"):
        raise ValueError("unexpected Grid item")
    own = block(style, width)
    parts = []
    for child, nested in children:
        if nested or child.keys() - {"width", "height", "background", "break-inside"}:
            raise ValueError("unexpected inner block")
        parts.append(block(child, own.width))
    total = sum(b.height for b in parts)
    if parts and (total != (own.height or total) or any(b.width != own.width for b in parts)):
        raise ValueError("expected full width block stack")
    absolute = "position" in style
    if not own.height and (not parts or absolute or not all(b.avoid for b in parts) or own.color is not None):
        raise ValueError("expected a transparent stack of avoid blocks")
    if absolute and ("break-before" in style or own.color is None):
        raise ValueError("unexpected positioned item")
    start = int(style["grid-row-start"]) - 1 if "grid-row-start" in style else None
    end = int(style["grid-row-end"]) - 1 if "grid-row-end" in style else None
    if (start is not None and start < 0) or (end is not None and (not absolute or start is None or start >= end)):
        raise ValueError("unexpected Grid row range")
    bottom = style.get("bottom")
    if bottom and (not absolute or not bottom.startswith("-")):
        raise ValueError("unexpected block-end inset")
    return Item(own.width, own.height or total, own.color, parts, absolute, start, end,
                style.get("align-self", align), pixels(bottom[1:]) if bottom else None, "break-before" in style)


def frame(source):
    boxes = Boxes(source)
    [[(host, [(grid, children)])]] = boxes.stack
    columns = int(host["columns"])
    outside = host.get("position") == "relative"
    host_style = {"width": "100px", "height": "100px", "columns": str(columns),
                  "column-gap": "0", "column-fill": "auto"}
    host_style.update({"position": "relative"} if outside else {"background": "red"})
    wrapper = grid == {"position": "relative"}
    if wrapper:
        [(grid, children)] = children
    if (boxes.matches != ["../../reference/ref-filled-green-100px-square.xht"] or
            columns not in (2, 4) or host != host_style or grid.get("display") != "grid" or
            grid.keys() - {"display", "position", "height", "grid-template-rows", "align-items"} or
            grid.get("position") != (None if outside or wrapper else "relative") or (outside and wrapper)):
        raise ValueError("unexpected positioned multicolumn panel")
    width = pixels(host["width"]) // columns
    height = pixels(grid["height"]) if "height" in grid else None
    rows = [None if t == "auto" else pixels(t) for t in grid.get("grid-template-rows", "").split()]
    items = [item(css, blocks, width, grid.get("align-items", "start")) for css, blocks in children]
    if not any(box.absolute for box in items):
        raise ValueError("missing positioned items")
    return measure(width, height, rows, items, outside=outside, wrapper=wrapper)


def panels(root, fixtures):
    common.check_reference(root)
    return {n: frame(common.source(f"css/css-break/grid/grid-item-oof-{n:03}.html", digest, root, fixtures))
            for n, digest in PIN.items()}


def native():
    return common.native("grid_positioned_break_wpt_test", "CGPUI_GRID_POSITIONED_BREAK_RESULT")


def main():
    return common.run(__doc__, PIN, panels, native, compare)


if __name__ == "__main__":
    raise SystemExit(main())
