"""Independent lowering of fixed, unwrapped flex strips to ordinary Grid."""
from collections import defaultdict
import re

from . import boxes, reference

LINE = {"display", "flex-direction", "column-gap", "row-gap", "writing-mode", "width", "height",
        "selected", "justify-content", "align-items", "padding-bottom", "margin-left"}
LEAF = {"width", "height", "selected", "box-sizing", "background-color", "z-index", "writing-mode",
        "text-align", "line-height", "font-family", "overflow-x", "overflow-y", "margin-top", "margin-left"}


def _strip(nodes, styles, i, line):
    s = styles[i]
    vertical = s.get("writing-mode") == "vertical-rl"
    direction = s.pop("flex-direction", "row")
    if (not line or s.keys()-LINE or s["display"] != "flex" or nodes[i]["text"].strip() or
            direction not in ("row", "row-reverse", "column", "column-reverse") or
            s.get("writing-mode") not in (None, "vertical-rl")):
        raise ValueError("unexpected reversed flex strip")
    reverse = direction.endswith("-reverse")
    row = direction.startswith("row")
    axis, other = ("column", "row") if row else ("row", "column")
    align, justify = ("align", "justify") if row else ("justify", "align")
    main = "width" if row != vertical else "height"
    m = "margin-left" if main == "width" else "margin-top"
    start = s.pop("justify-content", "flow-start")
    cross = s.pop("align-items", "normal")
    if start not in ("flow-start", "flow-end") or cross not in ("normal", "flow-start", "flow-end"):
        raise ValueError("unexpected strip alignment")
    s[justify+"-content"] = "end" if reverse != (start == "flow-end") else "start"
    if cross != "normal":
        s[align+"-items"] = "end" if cross == "flow-end" else "start"
    lengths = []
    for j, index in enumerate(line):
        item = styles[index]
        if (item.keys()-LEAF or not item.get(main) or
                item.keys() & ({"margin-left", "margin-top"}-{m})):
            raise ValueError("non-atomic strip child")
        size = boxes.px(item[main])
        margin = boxes.px(item.get(m, "0px"))
        if size <= 0 or margin < 0:
            raise ValueError("unsupported signed strip size")
        lengths.append(size+margin)
        item["grid-"+axis+"-start"] = str(len(line)-j if reverse else j+1)
        item["grid-"+other+"-start"] = "1"
    total = sum(lengths)+(len(line)-1)*boxes.px(s.get(axis+"-gap", "0px"))
    frame = styles[1]
    available = s.get(main, frame.get(main))
    if not available and main == "width" and not vertical:
        available = f'{boxes.root_box(frame, {})["width"]}px'
    if available and available != "min-content" and total > boxes.px(available):
        raise ValueError("reverse strip may require flex-shrink")
    # A fixed item and its start margin occupy one track. Track order,
    # not DOM order, changes in a reversed flexbox. The one cross track
    # fills the parent even if one item deliberately overflows its edge.
    s["display"] = "grid"
    s["grid-template-"+axis+"s"] = " ".join(f"{v:g}px" for v in (lengths[::-1] if reverse else lengths))
    s["grid-template-"+other+"s"] = "minmax(0px,1fr)"


def _dense(nodes, styles, children):
    for i in children[1]:
        s = styles[i]
        if delta := s.pop("transform", None):
            move = re.fullmatch(r"translate\(0px, (-?\d+px)\)", delta)
            if not move or "position" in s or "top" in s or children[i]:
                raise ValueError("unexpected dense translation")
            # Pure translation changes paint and stacking phase, never
            # the sibling slots or the intrinsic block contribution.
            s.update(position="relative", top=move[1])
        if not children[i]:
            continue
        if nodes[i]["text"].strip() or s.keys()-{"selected", "grid-row-start", "grid-column-start"}:
            raise ValueError("unexpected dense block group")
        s["display"] = "grid"
        if "grid-column-start" in s:
            # The transparent normal block holds fixed-height children
            # with no collapsing pairs of nonzero vertical margins.
            s["grid-auto-rows"] = "max-content"
            for j in children[i]:
                if "height" not in styles[j] or "margin-bottom" in styles[j]:
                    raise ValueError("unexpected dense block child")
                styles[j].pop("grid-column-start", None)
        else:
            j, = children[i]
            if styles[j] != {"display": "flex", "height": "100%", "selected": True}:
                raise ValueError("unexpected dense row group")
            for k in children[j]:
                styles[k].pop("grid-row-start", None)
            _strip(nodes, styles, j, children[j])


def lower(nodes, styles):
    children = defaultdict(list)
    for j, n in enumerate(nodes):
        children[n["parent"]].append(j)
    root = styles[1]
    if root.get("grid-auto-flow") == "dense":
        return _dense(nodes, styles, children)
    if root.get("display") == "flex":
        # Horizontal, unwrapped gallery of vertical columns. Each
        # non-growing column needs exactly its widest fixed child.
        if root.keys()-reference.BORDER-{"display", "width", "height", "selected"}:
            raise ValueError("unsupported outer flex layout")
        total = sum(max(boxes.px(styles[j]["width"]) for j in children[i]) +
                    boxes.px(styles[i].get("margin-left", "0px")) for i in children[1])
        if total > boxes.px(root["width"]):
            raise ValueError("outer flex columns may shrink")
        root.update({"display": "grid", "grid-auto-flow": "column", "grid-auto-columns": "max-content"})
    for i in children[1]:
        s = styles[i]
        if s.get("display") == "flex":
            _strip(nodes, styles, i, children[i])
        elif s == {"position": "relative", "selected": True} and all(
                styles[j].get("position") == "absolute" for j in children[i]):
            # Empty in-flow column. The positioned descendants keep
            # their own offsets and containing block.
            s["display"] = "grid"
        elif children[i] or s.get("position") != "absolute":
            raise ValueError("unexpected reverse reference group")
