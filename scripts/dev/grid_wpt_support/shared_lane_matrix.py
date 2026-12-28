"""Compare nested writing-mode matrices, including all border boxes and outlines."""
from . import boxes, diagram, float_diagrams, lanes_position, protocol, reference

COMMON = {"font-size", "selected", "display"}
AXES = {"direction", "writing-mode", "grid-template-columns", "grid-template-rows"}
INK = {"background-color", "outline-color", "outline-offset", "outline-width", "outline-style"}


def _orient(s):
    # On a text-free sideways-lr inline axis, inline-start and line-left
    # both flip relative to vertical-lr. Invert the direction and exchange
    # physical keywords; logical start/end stay logical in the new system.
    if s.get("writing-mode") == "sideways-lr":
        s["writing-mode"] = "vertical-lr"
        s["direction"] = "ltr" if s.get("direction") == "rtl" else "rtl"
        if s.get("justify-self") in ("left", "right"):
            s["justify-self"] = "right" if s["justify-self"] == "left" else "left"


def _build(nodes, styles, tree, lanes):
    if not nodes or len(styles) != len(nodes):
        raise ValueError("missing outlined grid")
    outer = styles[0].copy()
    if (nodes[0]["parent"] != -1 or outer.get("display") != "grid" or
            outer.keys() - COMMON - {"column-gap", "row-gap", "margin-top", "grid-template-columns", "width"}):
        raise ValueError("unexpected outer matrix")
    margin = boxes.px(outer.pop("margin-top", "0px"))
    if margin < 0:
        raise ValueError("overlapping matrix margin")
    flat, css, family, outlines = [nodes[0]], [outer], 0, []
    for i, (node, original) in enumerate(zip(nodes, styles, strict=True)):
        if node["tag"] != "div" or "image" in node or node["text"].strip() or original.get("font-size") != "0px":
            raise ValueError("expected a text-free matrix")
        if not i:
            continue
        s = original.copy()
        display = s.get("display")
        role = (len(flat)-1) % 3
        if display == "contents":
            if role or s.keys() - COMMON or node["parent"] != 0:
                raise ValueError("non-transparent matrix wrapper")
            family = i
            continue
        if not family or node["parent"] != (family if role == 0 else i-1):
            raise ValueError("missing direct outlined descendant")
        if role == 0:
            allowed = COMMON | INK | AXES | {"width", "height"}
            if display != "grid":
                raise ValueError("missing ordinary parent")
        elif role == 1:
            allowed = COMMON | INK | AXES | {"grid-column-start", "grid-row-start", "grid-column-end", "grid-row-end"}
            if display != ("grid-lanes" if lanes else "grid") or s.get("grid-template-columns") != "subgrid":
                raise ValueError("expected independent subgrid contexts")
        else:
            allowed = COMMON | {"width", "height", "grid-column-start", "justify-self",
                                "direction", "writing-mode", "background-color"}
            keys = ("left", "right") if lanes else ("start", "end")
            if display or s.get("justify-self") not in keys:
                raise ValueError("expected physical vs logical alignment")
        if s.keys() - allowed:
            raise ValueError("unexpected matrix style")
        _orient(s)
        if role != 2:
            color = reference.color(s.pop("outline-color", "transparent"))
            offset = boxes.px(s.pop("outline-offset", "0px"))
            if (s.pop("outline-style", "") != "solid" or s.pop("outline-width", "") != "1px"
                    or not color or offset not in (-1, 0)):
                raise ValueError("unsupported outline")
            outlines.append((color, offset))
        flat.append(node | {"parent": len(flat)-1 if role else 0})
        css.append(s)
    if len(flat) == 1 or (len(flat)-1) % 3:
        raise ValueError("incomplete matrix")
    row = diagram.request(flat, css, 0, diagram_type=tree)
    row["property"] = "grid-outlines"
    row["context"].update(shift_x=8, shift_y=max(8, margin))
    if lanes:
        row["context"].update(ordinary_grid_root=True, grid_profile=1)
    boxes_to_stroke = [b for child in row["children"] for b in (child, child["children"][0])]
    for box, (color, offset) in zip(boxes_to_stroke, outlines, strict=True):
        diagram.put_color(box, "outline", color)
        box["outline_offset"] = offset
    return row


def pair(test, styles, ref, css, name, flush, tree):
    if flush is not False:
        raise ValueError("unexpected matrix viewport")
    row = _build(test, styles, tree, True)
    target = _build(ref, css, diagram.Diagram, False)
    if len(row["children"]) != len(target["children"]):
        raise ValueError("different matrix sizes")
    return row | dict(reference=name, reference_case=target)


def compare(row, value, refs, paint):
    try:
        if (len(refs) != 1 or refs[0][0] != "ok" or
                protocol.request(0, row) == protocol.request(0, row["reference_case"])):
            raise ValueError("missing independent matrix reference")
        count = 1 + 3*len(row["children"])
        def read(text):
            bounds, ink = text.split(" | ")
            rects = paint(ink)
            if len(rects) < 8*len(row["children"]) or not float_diagrams.contained(rects):
                raise ValueError("missing or clipped outlines")
            return lanes_position._read(bounds, count), rects
        actual, ink = read(value)
        expected, target = read(refs[0][1])
        diff = sum(a != b for a, b in zip(actual, expected, strict=True))
        result = float_diagrams.compare(ink, target)
        if diff:
            result.update(status="failed", error="different matrix geometry")
        return result | dict(actual_boxes=actual, expected_boxes=expected, differing_boxes=diff)
    except ValueError as error:
        return dict(status="failed", error=str(error))
