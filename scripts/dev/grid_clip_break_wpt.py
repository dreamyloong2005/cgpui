"""Supplemental CSS Break Grid overflow and clipping. Outside the css-grid gate."""
import re

import grid_break_wpt as common
from grid_wpt_support.break_clip_geometry import Block, Host, compare, measure
from grid_wpt_support.break_panels import Boxes
from grid_wpt_support.break_tracks import pixels
from grid_wpt_support.harness_sources import declarations

SQUARE = "ref-filled-green-100px-square-only.html"
SQUARE_SHA = "16374b3cb3d9ecd468a0a6bd73977b8613a71623c556a556cb15b555dedfe95b"
PIN = {
    6: "22c73f0ec8b708b170d43bc30e0a44c39ae11b966e2a23cdb9df40bc40b820dd",
    8: "1f1dcdfad16652ee3bd969c0a0cc0a59b33eca223d6e57f8f787e6daade02d67",
    9: "9aa58bd29d1eb96cc0e3faede0ac81b5ba1367fefeb74718c4f02d61bf3546ad",
    12: "42101142d90c98dd189c56921ea754f154f6bf1427137802417958dd09a8669d",
    13: "f73356056724f46a7a123f86a2cc1354450d8506bbb0726d54ff201b3935ed8c",
}


class Blocks(Boxes):
    def __init__(self, html):
        rule = re.search(r"<style>\s*\.content\s*\{([^{}]+)\}\s*</style>", html)
        self.content = declarations(rule[1]) if rule else None
        super().__init__(html)

    def handle_starttag(self, tag, attrs):
        super().handle_starttag(tag, attrs)
        if tag == "div" and "class" in dict(attrs):
            if dict(attrs)["class"] != "content" or not self.content:
                raise ValueError("unexpected block class")
            style = self.stack[-2][-1][0]
            for name, value in self.content.items():
                style.setdefault(name, value)


def block(style, children, width):
    if children:
        [(inner, nested)] = children
        if (style.keys() != {"width", "background"} or style["background"] != "red" or
                inner.keys() != {"width", "height", "background"} or inner["background"] != "green" or nested):
            raise ValueError("unexpected painted wrapper")
        size = pixels(style["width"])
        return Block(size, pixels(inner["height"]), False, False, [(size, 0), (pixels(inner["width"]), 1)])
    if (style.keys() - {"width", "height", "contain", "break-before", "background"} or
            style.get("contain", "size") != "size" or style.get("break-before", "column") != "column" or
            style["background"] not in ("red", "green")):
        raise ValueError("unexpected Grid block")
    size = style.get("width", f"{width}px")
    w = 2 * width if size == "200%" else pixels(size)
    return Block(w, pixels(style["height"]), "contain" in style, "break-before" in style,
                 [(w, int(style["background"] == "green"))])


def frame(html):
    boxes = Blocks(html)
    [[(host, contents)]] = boxes.stack
    prefix, overlay = 0, []
    width = pixels(host["width"])
    if "columns" not in host:  # 012: a partially filled first fragmentainer.
        if host != {"width": "100px", "height": "100px", "background": "red"}:
            raise ValueError("unexpected multicolumn outer box")
        [(host, [(before, children), grid_box])] = contents
        if (children or before.keys() != {"contain", "height", "background"} or
                before["contain"] != "size" or before["background"] != "green"):
            raise ValueError("unexpected prefix")
        prefix = pixels(before["height"])
        contents = [grid_box]
    columns, page = int(host["columns"]), pixels(host["height"])
    gap = host.get("column-gap", host.get("gap"))
    gap = 0 if gap == "0" else pixels(gap)
    unit, remainder = divmod(width - (columns - 1) * gap, columns)
    hidden = host.get("overflow") == "hidden"
    if (remainder or unit <= 0 or not 0 <= prefix < page or host.get("overflow") not in (None, "hidden") or
            host.get("column-fill", "balance") not in ("auto", "balance") or
            host.get("column-rule") != (f"{gap}px solid green" if gap else None)):
        raise ValueError("unexpected column geometry")
    (grid, items), *overlays = contents
    if (not items or grid.get("display") != "grid" or
            grid.keys() - {"display", "height", "max-height", "overflow", "overflow-x", "align-content"} or
            grid.get("align-content", "center") != "center" or grid.get("overflow-x", "clip") != "clip" or
            grid.get("overflow", "clip") != "clip" or ("overflow" in grid) != ("max-height" in grid)):
        raise ValueError("unexpected clipping Grid")
    if overlays:
        [(mask, children)] = overlays
        if (host.get("position") != "relative" or children or mask.get("position") != "absolute" or
                mask.get("background") != "green" or mask.get("contain") != "size"):
            raise ValueError("unexpected absolute overlay")
        overlay = [pixels(mask[key]) for key in ("left", "top", "width", "height")]
    reference = SQUARE if overlay else "ref-filled-green-100px-square.xht"
    if boxes.matches != ["../../reference/" + reference]:
        raise ValueError("unexpected overflow reference")
    return measure(Host(unit, page, gap, hidden, prefix, overlay),
                   [block(style, children, unit) for style, children in items],
                   height=pixels(grid["height"]) if "height" in grid else None,
                   cap=pixels(grid["max-height"]) if "max-height" in grid else None,
                   center="align-content" in grid, clip_x="overflow-x" in grid or "overflow" in grid,
                   clip_y="overflow" in grid)


def panels(root, fixtures):
    common.check_reference(root)
    if 9 in PIN:
        ref = Boxes(common.source("css/reference/" + SQUARE, SQUARE_SHA, root))
        if ref.stack != [[({"background": "green", "width": "100px", "height": "100px"}, [])]]:
            raise ValueError("unexpected reference square")
    return {n: frame(common.source(f"css/css-break/grid/grid-container-fragmentation-{n:03}.html",
                                   digest, root, fixtures)) for n, digest in PIN.items()}


def native():
    return common.native("grid_clip_break_wpt_test", "CGPUI_GRID_CLIP_BREAK_RESULT")


def main():
    return common.run(__doc__, PIN, panels, native, compare)


if __name__ == "__main__":
    raise SystemExit(main())
