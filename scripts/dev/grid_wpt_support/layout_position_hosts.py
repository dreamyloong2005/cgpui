"""Containing blocks and static positions for an explicit subset of CSSOM offsets."""
import re

from . import boxes
from .measurements import Layout, metrics

_SIMPLE = {"data-expected-width", "data-expected-height", "data-offset-x", "data-offset-y"}
_ANCHOR = boxes.ITEM | {"font-family", "font-size", "line-height", "direction",
                        "width", "height", "color", "background-color"}
_PERCENT = boxes.ITEM | {"position", "left", "right", "top", "bottom", "width", "height"}
_LEAF = _ANCHOR | _PERCENT | {"selected", "padding-top", "padding-right",
                             "padding-bottom", "padding-left"}


def _translations(nodes, styles):
    # A pure translation does not affect offsetLeft/Top or offsetWidth/Height.
    # It does establish a containing block for fixed boxes: they then follow
    # the absolute positioning algorithm, not viewport placement.
    result = styles.copy()
    roots = {}
    for i, (node, style) in enumerate(zip(nodes, styles, strict=True)):
        p = node["parent"]
        if (p < 0 and style.get("selected") and style.get("display") == "grid"
                and style.get("position") == "relative" and
                re.fullmatch(r"translate\(-?\d+px, -?\d+px\)", style.get("transform", ""))):
            roots[i] = i
            result[i] = {k: v for k, v in style.items() if k != "transform"}
        elif p in roots:
            roots[i] = roots[p]
            if style.get("position") == "fixed":
                if p != roots[p] and (nodes[p]["parent"] != roots[p] or
                                      styles[p].keys() - _ANCHOR):
                    raise ValueError("ambiguous fixed containing block")
                result[i] = dict(style, position="absolute")
        if i in roots and metrics(node).keys() - _SIMPLE:
            raise ValueError("translated grid requires offset measurements")
    return result


class PositionedLayout(Layout):
    def __init__(self, nodes, styles):
        super().__init__(nodes, _translations(nodes, styles))

    def offset_origin(self, root, n):
        parent = self.nodes[n]["parent"]
        if (self.styles[root].get("intrinsic_host") and parent >= 0 and
                self.nodes[parent]["parent"] == root and self.styles[parent].get("position") == "relative"):
            return parent
        return super().offset_origin(root, n)

    def external_context(self, n, box):
        # The single static in-flow grid's containing block is a plain,
        # explicitly sized positioned wrapper. Reuse offsetParent adjustment
        # for the inverse coordinate map, including top margin collapse.
        root = self.nodes[n]["parent"]
        outer = self.nodes[root]["parent"]
        if outer < 0:
            return super().external_context(n, box)
        grid, wrapper = self.styles[root], self.styles[outer]
        if (self.nodes[outer]["parent"] >= 0 or self.children[outer] != [root] or
                self.nodes[outer]["text"].strip() or wrapper.get("position") != "relative" or
                wrapper.keys() - {"position", "width", "height", "selected"} or
                grid.get("display") != "grid" or "float" in grid or "writing-mode" in grid or
                not all(re.fullmatch(r"[1-9]\d*px", wrapper.get(k, "")) for k in boxes.SIDES)):
            return super().external_context(n, box)
        box.update(cb_width=boxes.px(wrapper["width"]), cb_height=boxes.px(wrapper["height"]),
                   cb_x=-self.adjustment(root, n, "x", "data-offset-x"),
                   cb_y=-self.adjustment(root, n, "y", "data-offset-y"))

    def item(self, n, indices):
        child = super().item(n, indices)
        node, style = self.nodes[n], self.styles[n]
        root = node["parent"]
        if (node["tag"] != "div" or root < 0 or self.styles[root].get("position") != "relative"
                or "writing-mode" in self.styles[root] or not self.children[n]
                or not self.active.intersection(self.children[n])):
            return child
        items = [i for i in self.children[n] if self.nodes[i]["tag"] != "br"]
        if (not items or any(self.nodes[i]["tag"] != "div" or self.children[i] or
                             self.nodes[i]["text"].strip() or "image" in self.nodes[i] for i in items)):
            return child
        if (style.keys() <= _ANCHOR and all(self.styles[i].get("position") == "absolute"
                                             for i in items)):
            self._positioned(n, items, child, indices)
        elif len(items) == 1 and style.keys() <= _PERCENT and not node["text"].strip():
            leaf = self.styles[items[0]]
            if (leaf.keys() == {"width", "height"} and
                    all(re.fullmatch(r"(?:\d{1,2}|100)%", v) for v in leaf.values())):
                # Native StyledElement resolves the percentages after layout
                # of the parent. Never precompute sizes from authored checks.
                indices.append(items[0])
                child = dict(boxes.dimensions(style), percent_host=True,
                             children=[boxes.dimensions(leaf)])
        return child

    def _positioned(self, n, items, host, indices):
        node, style = self.nodes[n], self.styles[n]
        if node["text"].strip():
            # Hard Ahem lines must precede all positioned descendants.
            offsets = node.get("offsets", [])
            if (len(offsets) != len(self.children[n]) or self.children[n][-len(items):] != items
                    or node["text"][offsets[-len(items)]:].strip() or "word_0" not in host):
                raise ValueError("mixed static position anchor")
        children = []
        for i in items:
            leaf = self.styles[i]
            if (leaf.keys() - _LEAF or
                    leaf.get("direction") != style.get("direction") or
                    ("direction" in style and not {"left", "right"}.intersection(leaf))):
                raise ValueError("unsupported static position leaf")
            children.append(boxes.dimensions(leaf))
            indices.append(i)
        host.update(block_anchor=True, children=children)
