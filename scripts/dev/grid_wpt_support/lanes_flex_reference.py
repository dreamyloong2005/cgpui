"""Lower single-line flex reference tracks to ordinary native Grid boxes.

Only the match document goes through this path. A non-shrinking line is
a sequence of fixed or max-content tracks. A single growing item gets
all remaining space, subject to its unbreakable min-content contribution.
"""
from collections import defaultdict

from . import boxes, diagram, lanes_flex_bounds, lanes_flex_space, reference


def matches(nodes, styles, first):
    return (styles[first].get("display") in ("grid", "inline-grid") and
            any(n["parent"] == first and s.get("display") == "flex"
                for n, s in zip(nodes, styles, strict=True)))


def _alignment(value, reverse=False):
    # Only flex-relative keywords reverse with flex-direction.
    value = {"flow-start": "flex-start", "flow-end": "flex-end"}.get(value, value)
    if value in ("normal", "flex-start", "flex-end"):
        return "end" if (value == "flex-end") != reverse else "start"
    if value in ("start", "end", "center", "stretch"):
        return value
    raise ValueError("unsupported flex reference alignment")


def _track(node, style, main, intrinsic=None):
    if (style.get("display", "block") not in ("block", "flex") or
            style.keys() & {"position", "order", "flex-basis", "flex-shrink", "writing-mode",
                            "direction", "justify-self", "min-" + main, "max-" + main} or
            any(k.startswith(("grid-", "padding-")) or
                k.startswith("margin-") and (k[7:] in boxes.SIDES[main] or boxes.px(style[k]) < 0) or
                (k.startswith("border-") and not k.endswith("-color")) for k in style) or
            any(style.get(k, "").endswith("%") for k in ("width", "height"))):
        raise ValueError("unsupported flex reference item")
    grow = style.pop("flex-grow", "0")
    fixed = style.get(main)
    if grow not in ("0", "1") or (grow == "1" and fixed):
        raise ValueError("unsupported flex reference growth")
    if intrinsic:
        return intrinsic
    if fixed:
        if boxes.px(fixed) < 0:
            raise ValueError("invalid flex track length")
        return fixed
    # In an unconstrained column, an inflexible paragraph contributes
    # its wrapped height at the used cross size. Keep the contribution
    # unknown below so verify() still rejects a finite main-size budget.
    if len(node["text"].split()) > 1 and (main != "height" or grow != "0"):
        raise ValueError("ambiguous intrinsic flex reference item")
    return "minmax(max-content, 1fr)" if grow == "1" else "max-content"


def _signed_line(styles, line, main, gap, reverse, shifts):
    # With fixed inflexible lengths (shrink checked below), flex uses the
    # signed sum of both margins and the border box. A single native track
    # represents the whole line: individual advances can be negative, so
    # splitting them into nonnegative Grid tracks would move later items.
    low, high = boxes.SIDES[main]
    cursor = 0
    for index in (reversed(line) if reverse else line):
        item = styles[index]
        if item.get("display") == "flex" or main not in item or "aspect-ratio" in item:
            raise ValueError("signed flex reference requires fixed atomic items")
        cursor += reference.length(item.pop("margin-" + low, "0px"))
        shifts[index] = (low, cursor)
        cursor += reference.length(item[main]) + reference.length(item.pop("margin-" + high, "0px")) + gap
    extent = cursor - gap
    if extent < 0:
        raise ValueError("negative total flex reference size")
    return extent


def _intrinsic_width(nodes, styles, line, width):
    # No flexing: a single line of inflexible text items with the same
    # intrinsic width as the container sums exactly those contributions.
    # An auto item's flex base also uses max-content at unconstrained width.
    if width not in ("min-content", "max-content"):
        return None
    for i in line:
        child = styles[i]
        if (child.get("display", "block") != "block" or not nodes[i]["text"].strip() or
                child.get("width", "max-content") != width or
                child.keys() & {"flex-grow", "aspect-ratio"}):
            return None
    return width


def _line(nodes, styles, parent, children, shifts, bounds, single_axis=None, outer_axis=None):
    style = styles[parent]
    line = children[parent]
    direction = style.pop("flex-direction", "row")
    if (direction not in ("row", "column", "row-reverse", "column-reverse") or not line or len(line) > 128 or
            nodes[parent]["text"].strip(reference.SPACE) or
            style.keys() & {"flex-wrap", "position", "writing-mode", "direction", "align-content",
                            "justify-items"} or any(k.startswith(("grid-template-", "grid-auto-")) for k in style)):
        raise ValueError("unsupported flex reference line")
    reverse = direction.endswith("-reverse")
    column = direction.startswith("column")
    main = "height" if column else "width"
    axis, other = ("row", "column") if column else ("column", "row")
    alignment, justify = ("justify", "align") if column else ("align", "justify")
    gap = boxes.px(style.get(axis + "-gap", "0px"))
    if outer_axis and (outer_axis != axis or main in style or "align-self" in style or
                       any(styles[i].get("display") == "flex" for i in line)):
        raise ValueError("unsupported nested flex reference track")
    if gap < 0:
        raise ValueError("invalid flex reference gap")
    place = _alignment(style.pop("justify-content", "normal"), reverse)
    if place == "stretch":
        raise ValueError("unsupported stretching flex reference justification")
    align = style.pop("align-items", "normal")
    if align != "normal":
        style[alignment + "-items"] = _alignment(align)
    style[justify + "-content"] = place
    style["display"] = "grid"
    tracks = []
    margins = {"margin-" + side for side in boxes.SIDES[main]}
    signed = any(margins & styles[i].keys() for i in line)
    intrinsic = None if column or signed else _intrinsic_width(nodes, styles, line, style.get("width"))
    minimum = gap*(len(line)-1)
    if signed:
        minimum = _signed_line(styles, line, main, gap, reverse, shifts)
    for i, index in enumerate(line):
        child = styles[index]
        # Line placement declarations have no effect on a Flex item.
        for key in ("grid-row-start", "grid-row-end", "grid-column-start", "grid-column-end"):
            child.pop(key, None)
        tracks.append(_track(nodes[index], child, main, intrinsic))
        if child.get("display") == "flex":
            size = _line(nodes, styles, index, children, shifts, bounds, outer_axis=axis)
        elif children[index]:
            raise ValueError("non-atomic flex reference leaf")
        elif intrinsic:
            size = None
        elif main in child:
            size = boxes.px(child[main])
        elif not nodes[index]["text"].strip(reference.SPACE) or index in bounds.guards:
            size = 0
        elif column and lanes_flex_bounds.word(nodes[index], child):
            size = boxes.px(child["line-height"])
        else:
            size = None
        if not signed:
            minimum = minimum + size if minimum is not None and size is not None else None
        if "align-self" in child:
            alignment_value = child.pop("align-self")
            child[alignment + "-self"] = ("stretch" if alignment_value == "normal"
                                           else _alignment(alignment_value))
        # Keep DOM paint order intact, even for a reversed line.
        if signed:
            child[justify + "-self"] = "start"
        child["grid-" + axis + "-start"] = "1" if signed else str(len(line) - i if reverse else i + 1)
        child["grid-" + other + "-start"] = "1"
    if sum("1fr" in t for t in tracks) > 1:
        raise ValueError("multiple growing flex reference items")
    if signed:
        tracks = [f"{minimum}px"]
        style.pop(axis + "-gap", None)
    elif reverse:
        tracks.reverse()
    style["grid-template-" + axis + "s"] = " ".join(tracks)
    # A single-line flexbox stretched across a fixed parent track keeps
    # that cross size even if a fixed child overflows into the next line.
    bounded = single_axis and single_axis[0] == axis and alignment + "-items" not in styles[nodes[parent]["parent"]]
    style["grid-template-" + other + "s"] = "minmax(0px,1fr)" if bounded else "auto"
    if not outer_axis:
        lanes_flex_space.verify(styles[nodes[parent]["parent"]], bounds.proof(parent, style, axis), axis, minimum,
                                shared=single_axis, intrinsic=intrinsic)
    return minimum


def request(nodes, styles, first, flush):
    if not matches(nodes, styles, first):
        raise ValueError("expected a Grid with flex reference tracks")
    clean = [dict(s) for s in styles]
    children = defaultdict(list)
    for i, node in enumerate(nodes):
        children[node["parent"]].append(i)
    if (len(nodes) - first > 256 or clean[first].keys() & {"direction", "writing-mode"} or
            nodes[first]["text"].strip(reference.SPACE) or
            any("image" in n for n in nodes[first:])):
        raise ValueError("unsupported flex reference direction")
    shifts = {}
    bounds = lanes_flex_bounds.Bounds(nodes, clean, first, children)
    single_axis = lanes_flex_space.single_axis(clean[first], [clean[i] for i in children[first]], flush)
    for i in children[first]:
        if clean[i].get("display") == "flex":
            _line(nodes, clean, i, children, shifts, bounds, single_axis)
        elif children[i] or clean[i].get("display", "block") != "block":
            raise ValueError("unexpected sibling of flex reference track")
    result = diagram.request(nodes, clean, first, flush=flush)
    # Internal offsets in GridPlacement preserve the original flex paint
    # phase. Synthesizing position:relative would put static siblings in
    # the positioned phase, changing their order relative to z-index:0.
    if shifts or bounds.guards:
        def apply(children, index):
            for box in children:
                if index in shifts:
                    side, offset = shifts.pop(index)
                    box["declarations"] += f";{side}:{offset}px"
                if index in bounds.guards:
                    if not box.get("paint_label"):
                        raise ValueError("missing native reference word")
                    box["flex_available_width"] = bounds.guards.pop(index)
                index = apply(box.get("children", ()), index+1)
            return index
        if apply(result["children"], first+1) != len(nodes) or shifts or bounds.guards:
            raise ValueError("unexpected native flex reference tree")
    result["adaptation"] = "single-line flex reference via ordinary native Grid"
    return result
