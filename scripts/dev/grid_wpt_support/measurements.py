"""Select and translate only WPT's authored checkLayout data attributes."""
from collections import defaultdict
import math

from . import boxes, descendants, flex_items, layout_labels, table_diagrams
from .parsing_cases import case, unsupported

METRICS = {"data-expected-width": "width", "data-expected-height": "height",
           "data-offset-x": "x", "data-offset-y": "y",
           "data-total-x": "x", "data-total-y": "y",
           "data-expected-client-width": "width", "data-expected-client-height": "height",
           "data-expected-bounding-client-rect-width": "width",
           "data-expected-bounding-client-rect-height": "height"}
EDGES = [edge + "-" + side for edge in ("margin", "padding")
         for side in ("top", "right", "bottom", "left")]
SCROLL = ("scroll-width", "scroll-height")
METRICS.update({"data-expected-" + key: key for key in (*EDGES, *SCROLL)})


def metrics(node):
    return {key: value for key, value in node["attrs"].items()
            if key.startswith(("data-expected-", "data-offset-", "data-total-")) and value}


class Layout:
    def __init__(self, nodes, styles):
        self.nodes, self.styles = nodes, styles
        self.children = defaultdict(list)
        self.active, self.covered = set(), set()
        descendants = set()
        for n, (node, style) in enumerate(zip(nodes, styles, strict=True)):
            parent = node["parent"]
            self.children[parent].append(n)
            if style.get("selected"):
                if parent >= 0:
                    self.active.add(parent)
                descendants.add(n)
            if parent in descendants:
                descendants.add(n)
        self.active.update(descendants)
        self.active = {i for i in self.active if metrics(nodes[i])}

    def external_context(self, n, box):
        raise ValueError("absolute child with external containing block")

    def item(self, n, indices):
        indices.append(n)
        node, style = self.nodes[n], self.styles[n]
        parent = self.styles[node["parent"]]
        box = boxes.dimensions(style)
        for name, default in (("writing-mode", "horizontal-tb"), ("direction", "ltr")):
            if style.get(name) != parent.get(name):
                box["declarations"] += ";" + name + ":" + style.get(name, default)
        if box.get("absolute") and "position" not in parent:
            self.external_context(n, box)
        if "content" in style:
            raise ValueError("unsupported CSS content")
        if "image" in node:
            if (self.children[n] or node["text"].strip() or style.get("display", "block") != "block"
                    or "::before" in style or "::after" in style):
                raise ValueError("unsupported replaced image context")
            if any(k.startswith(("padding-", "margin-")) and "%" in v for k, v in style.items()):
                raise ValueError("percentage decorations on replaced image")
            for key in ("image_width", "image_height"):
                box[key] = node["image"][key]
        elif "::before" in style or "::after" in style:
            pseudo = style.get("::before", {})
            if ("::after" in style or self.children[n] or node["text"].strip() or
                    style.get("font-size") != "0px" or pseudo.get("content") != '""' or
                    pseudo.get("display") != "inline-block" or pseudo["align"] not in ("top", "bottom")):
                raise ValueError("unsupported generated content")
            w, h = boxes.px(pseudo["width"]), boxes.px(pseudo["height"])
            # With a zero-height strut the line baseline is at the aligned
            # edge. Vertical text's line-over edge is on the right.
            box.update(min_content=w, max_content=w, line_height=h)
            if "writing-mode" in style:
                box["baseline_x"] = w if pseudo["align"] == "top" else 0
            else:
                box["baseline_y"] = h if pseudo["align"] == "bottom" else 0
        elif style.get("display") in ("grid", "inline-grid"):
            box.update(template=boxes.template(style), children=self.items(n, indices))
        elif style.get("display") == "flex":
            box.update(flex_items.content(n, self.nodes, self.styles, self.children))
        elif style.get("display") == "table":
            box.update(table_diagrams.empty_item(self, n))
        elif style.get("display", "block") not in ("block", "flow-root"):
            raise ValueError("unsupported item display " + style["display"])
        elif any(self.nodes[i]["tag"] != "br" for i in self.children[n]):
            box.update(descendants.content(n, self.nodes, self.styles, self.children))
        elif node["text"].strip():
            outer = self.nodes[node["parent"]]["parent"]
            nested = outer >= 0 and self.styles[outer].get("display") in ("grid", "inline-grid")
            box.update(layout_labels.leaf(node, style, parent, nested))
        return box

    def items(self, n, indices):
        if "image" in self.nodes[n] or "content" in self.styles[n]:
            raise ValueError("replaced grid container")
        if "::before" in self.styles[n] or "::after" in self.styles[n]:
            raise ValueError("generated grid item")
        if self.nodes[n]["text"].strip():
            return layout_labels.anonymous(self.nodes[n], self.styles[n], self.children[n], indices)
        return [self.item(i, indices) for i in self.children[n]]

    def offset_origin(self, root, n):
        if n == root:
            raise ValueError("offset relative to a different containing block")
        ancestor = self.nodes[n]["parent"]
        while ancestor != root:
            if ("ahem_line" in self.styles[root] and ancestor >= 0 and
                    self.styles[ancestor].get("position") == "relative"):
                return ancestor
            if ancestor < 0 or "position" in self.styles[ancestor]:
                raise ValueError("offset relative to a nested positioned ancestor")
            ancestor = self.nodes[ancestor]["parent"]
        return root

    def adjustment(self, root, n, key, metric):
        style, container = self.styles[n], self.styles[root]
        if key in SCROLL:
            if n != root or "ahem_line" in container:
                raise ValueError("scroll measurement needs a root grid snapshot")
            return 0
        if key in EDGES:
            if key.startswith("padding-") and n != root:
                return -boxes.px(style.get("border-" + key[8:] + "-width", "0px"))
            if key.startswith("margin-") and (n == root or style.get(key) == "auto"):
                raise ValueError("external or auto margin resolution")
            return 0
        if key in ("width", "height"):
            border = sum(boxes.px(style.get("border-" + side + "-width", "0px"))
                         for side in boxes.SIDES[key])
            return (border if n == root else 0) - (border if "client-" in metric and
                                                   "rect-" not in metric else 0)
        if "position" in container:
            return 0
        parent = self.nodes[root]["parent"]
        if parent < 0 or "position" not in self.styles[parent] or self.children[parent][0] != root:
            raise ValueError("offsetParent is not the grid or a simple wrapper")
        side = "left" if key == "x" else "top"
        wrapper = self.styles[parent]
        # A first in-flow block's top margin collapses outside an unpadded
        # wrapper unless the wrapper establishes another formatting context.
        collapse = (side == "top" and container.get("display") == "grid" and
                    "float" not in container and "padding-top" not in wrapper and
                    "border-top-width" not in wrapper and "overflow-y" not in wrapper and
                    "display" not in wrapper and "writing-mode" not in wrapper)
        return sum(boxes.px(v) for v in ("0px" if collapse else container.get("margin-" + side, "0px"),
                   container.get("border-" + side + "-width", "0px"),
                   self.styles[parent].get("padding-" + side, "0px")))

    def cases(self):
        if not self.active:
            yield unsupported(1, "no matching authored geometry")
            return
        roots = defaultdict(set)
        for n in sorted(self.active):
            root = None
            i = n
            while i >= 0:
                if self.styles[i].get("display") in ("grid", "inline-grid"):
                    root = i
                i = self.nodes[i]["parent"]
            if root is not None:
                roots[root].add(n)
        for root, targets in roots.items():
            line = self.nodes[root]["line"]
            parent = self.nodes[root]["parent"]
            style = self.styles[root]
            indices = [root]
            self.covered.update(targets)
            try:
                box = boxes.root_box(style, self.styles[parent] if parent >= 0 else {})
                if "ahem_line" in style:
                    box["ahem_line"] = style["ahem_line"]
                children = self.items(root, indices)
            except ValueError as e:
                yield unsupported(line, str(e))
                continue
            checks = []
            for n in sorted(targets):
                if n not in indices:
                    yield unsupported(self.nodes[n]["line"], "non-grid descendant target")
                    continue
                for metric, expected in metrics(self.nodes[n]).items():
                    try:
                        if metric not in METRICS or not math.isfinite(float(expected)):
                            raise ValueError("unsupported checkLayout metric: " + metric)
                        key = METRICS[metric]
                        check = dict(index=indices.index(n), key=key, value=float(expected),
                                     attribute=metric, authored=expected, line=self.nodes[n]["line"],
                                     mode="css" if key in EDGES else
                                     "rect" if "rect-" in metric else "offset")
                        origin = self.offset_origin(root, n) if key in ("x", "y") else root
                        if origin == root:
                            check["adjust"] = self.adjustment(root, n, key, metric)
                        else:
                            # Native coordinates are absolute; offsetTop/Left use
                            # the offsetParent's padding edge. Round only at the end.
                            check["relative_to"] = indices.index(origin)
                            edge = "border-left-width" if key == "x" else "border-top-width"
                            check["adjust"] = -boxes.px(self.styles[origin].get(edge, "0px"))
                        if metric.startswith("data-total-"):
                            edge = "border-left-width" if key == "x" else "border-top-width"
                            check["client"] = boxes.px(self.styles[n].get(edge, "0px"))
                        checks.append(check)
                    except ValueError as e:
                        yield unsupported(self.nodes[n]["line"], str(e))
            if checks:
                if any(c["key"] in SCROLL for c in checks):
                    box["measure_scroll"] = True
                css = boxes.template(style)
                if style.get("position") == "absolute" or "float" in style:
                    css += ";display:inline-grid"  # CSS shrink-to-fit
                yield case(line, "geometry", css, context=box,
                           children=children, checks=checks)
        for n in sorted(self.active - self.covered):
            yield unsupported(self.nodes[n]["line"], "target outside native Grid")
