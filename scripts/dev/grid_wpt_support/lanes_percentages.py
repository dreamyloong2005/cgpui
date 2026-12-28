"""Column-lane percentage probes containing one fixed-size, text-free block."""
import re

from . import boxes, diagram, reference
from .measurements import metrics
from .parsing_cases import case

FONT = {"font-family", "line-height"}
SIZES = {prefix + axis for axis in ("width", "height") for prefix in ("", "min-", "max-")}
FRAME = FONT | reference.BORDER | {"width", "height", "margin-right", "margin-bottom", "display",
                                  "grid-template-columns", "align-items", "justify-items", "selected"}
ITEM = FONT | SIZES | {"direction", "writing-mode", "background-color", "grid-column-start",
                      "grid-column-end", "grid-row-start", "grid-row-end"}


def matches(name):
    return bool(re.fullmatch(r"grid-lanes/items/column-item-percentage-sizes-\d+\.html", name))


def document(styles):
    # No viewport-relative metrics. Only text-free, explicitly sized
    # inline boxes in an ordinary block wrapper are independent snapshots.
    if not styles:
        raise ValueError("missing percentage fixture")
    doc, body = styles[0].pop("wrapper", ({}, {}))
    allowed = FONT | {"background-color"}
    if doc.keys() - allowed or body.keys() - allowed - {"margin-" + s for s in reference.SIDES}:
        raise ValueError("unsupported lane percentage viewport")


def declarations(item, *, fixed_width=False):
    physical = {k: v for k, v in item.items() if k in ITEM - FONT - {"background-color"}}
    if not physical.keys() & SIZES:
        raise ValueError("missing percentage constraints")
    for key in physical.keys() & SIZES:
        if fixed_width and key.endswith("width") and re.fullmatch(r"\d+px", item[key]):
            continue
        if not re.fullmatch(r"\d+(?:\.\d+)?%|calc\(\d+(?:\.\d+)?% [+-] \d+(?:\.\d+)?px\)", item[key]):
            raise ValueError("unsupported lane percentage expression")
    # A text-free sideways-lr box shares its block flow with vertical-lr
    # and reverses its inline direction. No glyph orientation is involved.
    mode = item.get("writing-mode")
    if mode == "sideways-lr":
        physical.update({"writing-mode": "vertical-lr",
                         "direction": "ltr" if item.get("direction") == "rtl" else "rtl"})
    elif mode not in (None, "vertical-lr", "vertical-rl"):
        raise ValueError("unknown lane percentage item orientation")
    return boxes.declarations(physical, ITEM)


def snapshot(nodes, styles, children, i, checks):
    root = styles[i]
    parent = nodes[i]["parent"]
    if (parent < 0 or nodes[parent]["parent"] != -1 or styles[parent].keys() - FONT or
            len(children[i]) != 1 or root.keys() - FRAME or metrics(nodes[i]) or
            root.get("display") != "inline-grid-lanes" or root.get("align-items") != "start" or
            root.get("justify-items") != "start" or "grid-template-columns" not in root):
        raise ValueError("unsupported lane percentage container")
    j, = children[i]
    item = styles[j]
    if (item.keys() - ITEM or len(children[j]) != 1 or
            metrics(nodes[j]).keys() != {"data-expected-width", "data-expected-height"}):
        raise ValueError("unsupported percentage item")
    k, = children[j]
    content = styles[k]
    if (any(nodes[m]["tag"] != "div" or nodes[m]["text"].strip() for m in (parent, i, j, k)) or
            children[k] or metrics(nodes[k]) or content.keys() - FONT - {"width", "height", "direction", "writing-mode"} or
            any(content.get(k) != item.get(k) for k in ("direction", "writing-mode")) or
            not {"width", "height"} <= (root.keys() & content.keys())):
        raise ValueError("expected a fixed-size lane block")
    for axis in ("width", "height"):
        boxes.px(root[axis])
    context = boxes.root_box(root, {})
    context.update(grid_profile=1, lane_fixed_content=True)
    diagram.stroke(context, root, True)
    child = dict(block_width=boxes.px(content["width"]), block_height=boxes.px(content["height"]),
                 declarations=declarations(item))
    css = boxes.declarations(root, boxes.GRID)
    return case(nodes[i]["line"], "geometry", css, context=context, children=[child],
                checks=list(checks(nodes[j], 1, context)))
