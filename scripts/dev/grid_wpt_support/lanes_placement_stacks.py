"""Independent match-side block/flex stacks used by Grid Lanes diagrams."""
from collections import defaultdict
import re

from . import boxes, lanes_diagram, reference

METRICS = {"font-family", "font-size", "line-height", "selected", "display"}
PLACEMENT = {"grid-" + axis + "-" + edge for axis in ("row", "column") for edge in ("start", "end")}
PADDING = {"padding-" + side for side in reference.SIDES}


def _translation(style):
    if "transform" not in style:
        return
    # A pure translation of a static subtree with no abspos descendants
    # has the same offsets and paint phase as relative positioning here.
    move = lanes_diagram.TRANSLATE.fullmatch(style.pop("transform"))
    if not move or style.keys() & {"position", "z-index", *reference.SIDES}:
        raise ValueError("unsupported stack translation")
    style.update(position="relative", left=move[1], top=move[2] or "0px")


def _shared_track(root, siblings, column, parent):
    # A single grid track shared by exactly one row/column of flex boxes.
    # Do not translate a fixed flex line if its items might need to shrink.
    main, axis, other = ("height", "row", "column") if column else ("width", "column", "row")
    if (root.keys() & {"grid-auto-rows", "grid-auto-columns", "grid-template-areas",
                       "max-" + main, "align-content", "justify-content", "justify-items"} or
            root.get("grid-template-" + axis + "s", "auto") not in ("auto", "1fr") or
            "align-items" in root and not column):
        raise ValueError("ambiguous shared reference track")
    # A nonspanning fixed-width item sets a lower bound on the minimum
    # of the same implicit auto column, even in a min-content container.
    if (not column and "grid-template-columns" not in root and "grid-column-end" not in parent
            and parent.get("grid-column-start", "").isdecimal() and "margin-top" not in parent):
        widths = [boxes.px(s["width"]) for s in siblings
                  if s.get("grid-column-start") == parent["grid-column-start"] and "width" in s
                  and not s.keys() - METRICS - {"grid-column-start", "grid-row-start", "width", "background-color"}]
        if widths:
            return max(widths)
    tracks = root.get("grid-template-" + other + "s", "")
    repeat = re.fullmatch(r"repeat\((\d+), *[1-9]\d*(?:px|fr)\)", tracks)
    if not repeat and not re.fullmatch(r"[1-9]\d*px(?: [1-9]\d*px)*", tracks):
        raise ValueError("unknown reference track count")
    count = int(repeat[1]) if repeat else len(tracks.split())
    used = 0
    for s in siblings:
        key = "grid-" + other + "-start"
        if s.keys() & (PLACEMENT - {key} | {"order", "justify-self", "align-self"}):
            raise ValueError("unsupported flex reference placement")
        if key not in s or s[key] == str(used + 1):
            used += 1
        elif match := re.fullmatch(r"span ([1-9]\d*)", s[key]):
            used += int(match[1])
        else:
            raise ValueError("nonconsecutive reference placement")
    if used > count:
        raise ValueError("multiple flex reference lines")
    return boxes.root_box(root, {}).get(main, float("inf") if column else 0)


def _line(parent, line, root, siblings):
    flex = parent.get("display") == "flex"
    direction = parent.pop("flex-direction", "row" if flex else "column")
    column, reverse = direction.startswith("column"), direction.endswith("-reverse")
    if not flex and (direction != "column" or parent.keys() & {"column-gap", "row-gap"}):
        raise ValueError("unexpected block stack style")
    if (direction not in ("column", "row", "column-reverse", "row-reverse") or
            parent.get("display", "block") not in ("flex", "block") or
            parent.keys() - METRICS - PLACEMENT - {"column-gap", "row-gap", "transform",
                                                   "margin-top", "flex-shrink"}):
        raise ValueError("unsupported reference line")
    main, axis, other = ("height", "row", "column") if column else ("width", "column", "row")
    low, high = ["margin-" + side for side in boxes.SIDES[main]]
    justify = "align" if column else "justify"
    gap = boxes.px(parent.pop(axis + "-gap", "0px"))
    parent.pop(other + "-gap", None)
    parent.pop("flex-shrink", None)  # Not itself a flex item.
    cursor = previous = 0
    for item in (reversed(line) if reverse else line):
        if (item.keys() - METRICS - PLACEMENT - {low, high} - PADDING -
                {"width", "height", "background-color", "transform", "position", "z-index"} or
                ("z-index" in item and not flex) or
                item.get("display", "block") != "block" or item.get("position") not in (None, "relative")
                or main not in item):
            raise ValueError("expected fixed stack item")
        for key in PLACEMENT:
            item.pop(key, None)  # Inapplicable in the original formatting context.
        start = boxes.px(item.pop(low, "0px"))
        # Siblings in a BFC collapse adjoining vertical margins; flex items don't.
        cursor += (previous + start if flex else max(0, previous, start) + min(0, previous, start))
        item[low] = f"{cursor:g}px"
        item[justify + "-self"] = "start"
        item.update({"grid-row-start": "1", "grid-column-start": "1"})
        cursor += boxes.px(item[main]) + gap
        cursor += sum(boxes.px(item.get("padding-" + side, "0px")) for side in boxes.SIDES[main])
        previous = boxes.px(item.pop(high, "0px"))
        _translation(item)
    advance = max(0, cursor - gap + previous)
    # Auto-sized implicit rows can expand for an entire column of items.
    automatic = column and not root.keys() & {"height", "max-height", "grid-template-rows", "grid-auto-rows"}
    if not column and root.get("width") == "max-content" and "grid-template-columns" not in root:
        automatic = not root.keys() & {"grid-auto-columns", "max-width"}
    if flex and not automatic and advance > _shared_track(root, siblings, column, parent):
        raise ValueError("possibly shrinking placement stack")
    parent.update(display="grid")
    parent["grid-template-" + axis + "s"] = f"{advance:g}px"
    parent["grid-template-" + other + "s"] = "minmax(0px, 1fr)"
    parent[justify + "-content"] = "end" if reverse else "start"


def lower(nodes, styles, first):
    """Translate reference subtrees only. Native Grid places all siblings."""
    children = defaultdict(list)
    for i in range(first+1, len(nodes)):
        if nodes[i]["parent"] < first or "image" in nodes[i]:
            raise ValueError("unexpected placement subtree")
        children[nodes[i]["parent"]].append(i)
    root = styles[first]
    if root.get("display") not in ("grid", "inline-grid") or root.keys() & {"writing-mode", "direction"}:
        raise ValueError("expected horizontal reference grid")
    siblings = [styles[i] for i in children[first]]
    for i in children[first]:
        if children[i]:
            if (nodes[i]["text"].strip(reference.SPACE) or any(children[j] for j in children[i])):
                raise ValueError("nested placement stack")
            _line(styles[i], [styles[j] for j in children[i]], root, siblings)
        _translation(styles[i])
    return styles
