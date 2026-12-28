"""Prove room for single-line reference Flex tracks without guessing glyph sizes."""
import re

from . import boxes, lanes_flex_space, reference


def _leading(parent, styles, items):
    # Sparse auto-placement fills the first explicit row in source order
    # unless a positioned sibling or a leading span can reserve its cells.
    columns = re.fullmatch(r"repeat\(([1-9]\d*), *[1-9]\d*px\)", parent.get("grid-template-columns", ""))
    if (not columns or parent.get("display") != "grid" or parent.get("grid-auto-flow", "row") != "row" or
            parent.keys() & {"grid-template-areas", "align-items", "grid-auto-columns"}):
        return set()
    count = int(columns[1])
    for pos, index in enumerate(items):
        s = styles[index]
        if (s.keys() & ((boxes.ITEM - {"grid-column-start"}) | {"position"}) or
                s.get("display", "block") not in ("block", "flex")):
            return set()
        if "grid-column-start" in s:
            span = re.fullmatch(r"span ([1-9]\d*)", s["grid-column-start"])
            if pos < count or not span or int(span[1]) > count:
                return set()
    return set(items[:count])


def word(node, style):
    # One unbreakable token has one line even when the cross size is tiny.
    return (style.get("font-family") == "monospace" and "line-height" in style and
            not style.keys() & {"aspect-ratio", "white-space", "word-break", "overflow-x", "overflow-y"} and
            re.fullmatch("[a-zA-Z0-9]+", node["text"].strip(reference.SPACE)))


class Bounds:
    def __init__(self, nodes, styles, first, children):
        self.leading = _leading(styles[first], styles, children[first])
        self.guards = {}
        for i in children[first]:
            s = styles[i]
            if (s.get("display") != "flex" or s.get("flex-direction", "row") not in ("row", "row-reverse")
                    or s.keys() & {"width", "justify-self", "aspect-ratio"} or "justify-items" in styles[first]):
                continue
            width = lanes_flex_space.fixed_area(styles[first], s, "column")
            if width is None or width == float("inf"):
                continue
            line = children[i]
            free = width - boxes.px(s.get("column-gap", "0px")) * (len(line)-1)
            growing = None
            for j in line:
                item = styles[j]
                if children[j] or any("margin-" + side in item for side in boxes.SIDES["width"]):
                    break
                if "width" in item and re.fullmatch(r"\d+(?:\.\d+)?px", item["width"]):
                    free -= boxes.px(item["width"])
                elif (growing is None and item.get("flex-grow") == "1" and "width" not in item and
                      word(nodes[j], item)):
                    growing = j
                else:
                    break
            else:
                # Check the native advance against this remainder at measurement
                # time, never feed it to the Grid tree as a width or flex basis.
                if growing is not None and free > 0:
                    self.guards[growing] = free

    def proof(self, index, style, axis):
        # This placement is only for the capacity proof. Native Grid still
        # auto-places the original, unmodified line in the reference tree.
        if index in self.leading and axis == "row":
            return style | {"grid-row-start": "1"}
        return style
