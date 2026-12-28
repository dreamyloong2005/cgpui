"""Block-axis checkLayout probes: table rows of empty cells or fixed 1em atoms.

Only reviewed fixtures use this host. The wire carries CSS lengths and
cell contents; native code measures both items and Grid computes offsets.
"""
from hashlib import sha256
import re

from . import boxes
from .harness_sources import declarations
from .layout_atomic_baselines import atoms, pairs

DIGESTS = {
    "alignment/grid-align-baseline-table-001.html": "ae98a194795d055e2d51c6ebc79855aea951fe0d340551cca83daab6fc432be0",
    "alignment/grid-align-baseline-table-002.html": "41b11998404b0e26382d764694cb6b9f926f3d539af97efa3b554c9b5a019466",
    "alignment/grid-align-baseline-table-003.html": "9fcc3312ef552d36891dec7353ffe9f72dcaa6c08e0e4c4a663fa5d1d7df76f9",
}


def _styles(source):
    sheet, = re.findall(r"<style>(.*?)</style>", source, re.S)
    rules = {k.strip(): declarations(v) for k, v in re.findall(r"([^{}]+)\{([^{}]*)}", sheet)}
    grid = rules[".target"]
    common = rules[".target > div, .target td"]
    span = rules[".target span"]
    cell, caption = rules[".target td"], rules[".target caption"]
    if (set(rules) != {".target", ".target > div, .target td", ".target table", ".target span",
                       ".target td", ".target caption"}
            or grid.get("display") != "grid" or grid.get("position") != "relative"
            or grid.keys() - {"display", "grid-auto-flow", "justify-items", "position", "writing-mode"}
            or rules[".target table"] != {"border-spacing": "0"}
            or common.get("line-height") != "0" or common.keys() - {"background", "font-size", "line-height"}
            or span.get("display") != "inline-block" or span.get("width") != "1em" or span.get("height") != "1em"
            or span.keys() - {"display", "width", "height", "outline", "outline-offset"}
            or set(cell) != {"padding", "min-width", "min-height"}
            or caption.keys() - {"margin", "block-size", "background"}):
        raise ValueError("unsupported baseline table style")
    table = dict(cell_padding=boxes.px(cell["padding"]),
                 cell_min_inline=boxes.px(cell["min-" + boxes.inline_axis(grid)]),
                 caption_size=boxes.px(caption["block-size"]), caption_margin=boxes.px(caption["margin"]))
    return grid, common["font-size"], table


def _rows(table, font, values):
    if table.tag != "table" or "class" in table.attrib:
        raise ValueError("expected an unclassed table")
    rows = table.findall("tr")
    if not rows or not len(rows[0]) or len(rows) > 6 or len(rows[0]) > 6:
        raise ValueError("unsupported table dimensions")
    values.update(table_rows=len(rows), table_columns=len(rows[0]))
    for node in table:
        if node.tag == "tr":
            continue
        style = declarations(node.get("style", ""))
        side = style.get("caption-side", "top")
        if (node.tag != "caption" or side not in ("top", "bottom") or len(node)
                or node.attrib.keys() - {"style"} or style.keys() - {"caption-side"}):
            raise ValueError("unexpected caption")
        key = "caption_before" if side == "top" else "caption_after"
        if key in values:
            raise ValueError("multiple captions on one side")
        values[key] = True
    for r, row in enumerate(rows):
        align = declarations(row.get("style", ""))
        if (row.attrib.keys() - {"style"} or align not in ({}, {"vertical-align": "baseline"})
                or len(row) != len(rows[0])):
            raise ValueError("expected rectangular rows with uniform alignment")
        values[f"aligned_{r}"] = bool(align)
        for c, cell in enumerate(row):
            style = declarations(cell.get("style", ""))
            border = re.fullmatch(r"solid (\d+px)", style.get("border", "solid 0px"))
            lines = atoms(cell)
            if (cell.tag != "td" or cell.attrib.keys() - {"style"} or not border
                    or style.keys() - {"font-size", "border"} or bool(lines) != bool(align)):
                raise ValueError("unsupported baseline cell")
            i = r * len(row) + c
            values[f"font_{i}"] = boxes.px(style.get("font-size", font))
            values[f"border_{i}"] = boxes.px(border[1])
            values[f"lines_{i}"] = lines
    return values


def extract(source):
    grid, font, table = _styles(source)
    return pairs(source, grid, font, lambda item: _rows(item, font, table.copy()))


def cases(path, name):
    data = path.read_bytes()
    if sha256(data).hexdigest() != DIGESTS.get(name):
        raise ValueError("unreviewed baseline table fixture")
    return extract(data.decode("utf8"))
