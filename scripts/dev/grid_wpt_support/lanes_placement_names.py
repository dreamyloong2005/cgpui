"""Named-line panels: compare native lane and regular Grid border boxes.

The match diagrams intentionally use different line names, spans, and
row positioning. Compare every label and every thin marker in DOM order.
"""
import re

from . import boxes, lanes_position, reference

PATH = re.compile(r"grid-lanes/grid-placement/grid-lanes-grid-placement-named-lines-(?:dense-packing-)?00[12]\.html")
FONT = {"font-size": "15px", "line-height": "15px", "font-family": "monospace"}
PAINT = FONT.keys() | reference.BORDER | {"background-color", "selected"}
ROOT = PAINT | {"display", "grid-template-columns", "grid-template-areas", "grid-auto-columns",
                "grid-lanes-pack", "grid-auto-flow", "position", "column-gap", "row-gap", "padding-left", "padding-right"}
LINES = {"grid-" + a + "-" + b for a in ("column", "row") for b in ("start", "end")}


def _panels(nodes, styles, lanes):
    panels = []
    roots = [i for i, n in enumerate(nodes) if n["parent"] == -1]
    if len(roots) not in (2, 4) or roots[0] != 0:
        raise ValueError("unexpected named line gallery")
    for a in range(0, len(roots), 2):
        pre, first = roots[a:a+2]
        end = roots[a+2] if a+2 < len(roots) else len(nodes)
        style = styles[first]
        if (nodes[pre]["tag"] != "pre" or first != pre + 1 or nodes[first]["tag"] != "div"
                or style.get("display") != ("grid-lanes" if lanes else "grid")
                or style.get("position") != "relative" or style.keys() - ROOT or end - first != 40
                or any(s.get(k) != v for s in styles[pre:end] for k, v in FONT.items())):
            raise ValueError("unexpected named placement panel")
        row = lanes_position.root_case(nodes[first], style, {"width": "800px"})
        if lanes:
            if "40px" != style.get("grid-auto-columns") or not re.fullmatch(
                    r"\[A-start\] 60px 60px 60px", style.get("grid-template-columns", "")):
                raise ValueError("unsupported named track sizes")
            if "grid-lanes-pack" in style:
                row["declarations"] += ";grid-lanes-pack:" + style["grid-lanes-pack"]
        elif not re.fullmatch(r"(?:40px|60px)(?: (?:40px|60px))+", style.get("grid-template-columns", "")):
            raise ValueError("unsupported reference track sizes")
        ink = [(nodes[pre]["text"], styles[pre])]
        for i in range(first, end):
            n, s = nodes[i], styles[i]
            text = n["text"].strip(reference.SPACE)
            ink.append((n["tag"], text.strip(), {k: v for k, v in s.items() if k in PAINT}))
            if i == first:
                continue
            if n["parent"] != first or "image" in n:
                raise ValueError("unexpected named placement descendant")
            item = boxes.dimensions(s)
            if n["tag"] == "x":
                # A short monospace label on fixed >=40px tracks. The
                # source's NBSP also establishes a real line box; an empty
                # ordinary Grid item instead stretches with its siblings.
                if (s.keys() - PAINT - LINES or not re.fullmatch(r"(?:\xa0|(?:[AB] )?-?\d|[AB])?", text)
                        or not text and lanes):
                    raise ValueError("unexpected named line label")
                if text:
                    item["height"] = boxes.px(s["line-height"])
            elif (n["tag"] != "y" or text or s.get("position") != "absolute"
                  or s.get("height") != "0px" or s.get("right") != "0px" or s.get("left") != "0px"
                  or "top" not in s or s.keys() - PAINT - LINES - {"position", "height", *reference.SIDES}):
                raise ValueError("unexpected named line marker")
            row["children"].append(item)
        panels.append((row, ink))
    return panels


def requests(nodes, styles, ref, css, match):
    cases = []
    for (row, a), (target, b) in zip(_panels(nodes, styles, True), _panels(ref, css, False), strict=True):
        # The grid-column-end panel lists the negative line labels in
        # reverse order. Associate them *after* native placement by text;
        # never sort either input tree (it changes auto-placement order).
        if a != b:
            if (a[:2] != b[:2] or a[22:] != b[22:] or
                    any(t[0] != "x" for t in a[2:22]) or len({t[1] for t in b[2:22]}) != 20):
                raise ValueError("different named placement paint or labels")
            order = [b[2:22].index(label) + 1 for label in a[2:22]]
            if sorted(order) != list(range(1, 21)):
                raise ValueError("duplicate named line labels")
            row["named_label_order"] = order
        cases.append(row | dict(reference_case=target, reference=match, panel_index=len(cases)))
    return cases


def match_labels(boxes, order):
    if len(boxes) != 40 or sorted(order) != list(range(1, 21)):
        raise ValueError("invalid named line order")
    for i, (x, y, w, h) in enumerate(boxes[1:21], 1):
        if any(x < a+c and a < x+w and y < b+d and b < y+h for a, b, c, d in boxes[1:i]):
            raise ValueError("reordered named labels overlap")
    return [boxes[0], *(boxes[i] for i in order), *boxes[21:]]
