"""Out-of-flow alignment in LTR and RTL compared to independent ordinary grids."""
import re

from . import boxes, glyph_paint, lanes_position, reference

PATH = re.compile(r"grid-lanes/alignment/(?:row|column)-grid-lanes-alignment-positioned-items-00[1-4]\.html")
FONT = {"font-size", "font-family", "line-height", "direction", "selected"}
EDGE = reference.BORDER | {"padding-"+s for s in reference.SIDES}
MARGIN = {"margin-"+s for s in reference.SIDES}
ALIGN = {"align-items", "justify-items", "grid-template-columns", "grid-template-rows"}
ROOT = {"display", "position", "width", "height", "column-gap", "row-gap", "background-color"}
ITEM = {"position", "grid-column-start", "grid-column-end", "grid-row-start", "grid-row-end",
        "justify-self", "align-self", "background-color"}
FLEX = {"display": "flex", "justify-content": "center", "align-items": "center"}


def _panels(nodes, styles, lane):
    roots = [i for i, n in enumerate(nodes) if n["parent"] == -1]
    if len(roots) != 2 or roots[0] or any(n["tag"] not in ("div", "br") for n in nodes):
        raise ValueError("unexpected positioned alignment gallery")
    for start, end in zip(roots, [roots[1], len(nodes)], strict=True):
        root = styles[start]
        if (root.keys() - FONT - EDGE - MARGIN - ALIGN - ROOT or root.get("position") != "relative" or
                root.get("display") != ("grid-lanes" if lane else "grid") or
                root.get("direction") != ("rtl" if start else None) or root.get("font-family") != "monospace"):
            raise ValueError("unexpected positioned alignment root")
        clean = {k: v for k, v in root.items() if k not in MARGIN}
        row = lanes_position.root_case(nodes[start], clean)
        # The transparent margins and static paint surrounding each grid
        # must agree before we compare absolute children in source order.
        signature = [{k: v for k, v in root.items() if k not in ALIGN | {"display", "height"}}]
        j = start + 1
        while j < end:
            item, node = styles[j], nodes[j]
            if (node["tag"] != "div" or node["parent"] != start or item.get("position") != "absolute" or
                    "background-color" not in item or not node["text"].strip() or
                    any(root.get(k) != item.get(k) for k in FONT)):
                raise ValueError("expected a labelled absolute child")
            signature.append((item, node["text"]))
            child = boxes.dimensions(item)
            if item.get("display") == "flex":
                # Centered text in a fixed box cannot affect the parent
                # sizing. Its formatting and exact string are matched.
                if (not FLEX.items() <= item.items() or not {"width", "height"} <= item.keys() or
                        item.keys() - ITEM - FONT - reference.BORDER - FLEX.keys() - {"width", "height"} or
                        not re.fullmatch("[a-zA-Z-]+", node["text"])):
                    raise ValueError("unmatched child flex label")
            else:
                lines = node["text"].split("\0")
                if (item.keys() - ITEM - FONT or item.get("font-size") != item.get("line-height") or
                        not all(re.fullmatch(r"X+( X+)*", line) for line in lines)):
                    raise ValueError("unexpected position label")
                # Only X and spaces in one monospace face. The widest
                # forced line supplies max-content; native metrics verify
                # that even the narrowest column cannot soft-wrap it.
                text = max(lines, key=len)
                child.update(glyph_paint.label(text, {k: v for k, v in item.items() if k != "direction"}))
                child.update(forced_lines=len(lines), line_limit=100)
                for k in range(j+1, j+len(lines)):
                    if k >= end or nodes[k]["tag"] != "br" or nodes[k]["parent"] != j:
                        raise ValueError("unmatched forced break")
                    signature.append(styles[k])
                j += len(lines)-1
            row["children"].append(child)
            j += 1
        yield row, signature


def requests(nodes, styles, ref, css, match, flush):
    if flush is not True:
        raise ValueError("unexpected positioned alignment viewport")
    result = []
    for (row, a), (target, b) in zip(_panels(nodes, styles, True), _panels(ref, css, False), strict=True):
        if a != b or len(row["children"]) not in (4, 6, 9):
            raise ValueError("different positioned alignment ink")
        result.append(row | dict(reference=match, reference_case=target, panel_index=len(result),
                                 nonempty_labels=True))
    return result
