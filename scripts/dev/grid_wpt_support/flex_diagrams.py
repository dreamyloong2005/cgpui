"""One-line flex hosts for ordinary Grid match diagrams.

Only definite cross sizes, stretch alignment and unambiguous free-space
distribution. The native FlexElement owns both placement and relayout.
"""
from . import boxes, diagram, reference
from .parsing_cases import case

ROOT = (reference.BLOCK - {"position", "top", "left", "margin-bottom"} |
        {"align-content", "align-items", "justify-content", "column-gap", "row-gap",
         "flex-direction", "flex-wrap", "min-height"})
ITEM = {"display", "width", "height", "selected", "background-color", "color",
        "align-self", "justify-self", "flex-basis", "flex-shrink", "flex-grow"}
FLEX = {"flex-direction", "flex-wrap", "flex-basis", "flex-shrink", "flex-grow"}


def container(style, count, flush):
    column = style.get("flex-direction") == "column"
    if (style.keys() - ROOT or style.get("display") != "flex" or
            style.get("flex-direction", "row") not in ("row", "column") or
            style.get("align-items", "normal") not in ("normal", "stretch") or
            style.get("justify-content", "normal") not in
            ("normal", "stretch", "start", "flex-start", "flow-start")):
        raise ValueError("unsupported flex diagram host")
    # In nowrap align-content does not apply. In a wrapping host with
    # one item, stretch distributes all extra cross space to its line.
    if style.get("flex-wrap", "nowrap") != "nowrap" and (
            style["flex-wrap"] != "wrap" or count != 1 or
            style.get("align-content", "normal") not in ("normal", "stretch")):
        raise ValueError("unsupported flex line distribution")
    box = boxes.root_box(style, {"width": "800px" if flush else "784px"})
    if (box.get("width", 0) <= 0 or "height_percent" in box or
            ("height" in style and box.get("height", 0) <= 0) or
            (not column and "height" not in box)):
        raise ValueError("indefinite flex line")
    gap = boxes.px(style.get("row-gap" if column else "column-gap", "0px"))
    return dict(box, column=column, main_gap=gap)


def validate_item(layout, i, style):
    grid = style.get("display") == "grid"
    allowed = ITEM | (boxes.GRID - {"direction", "writing-mode"} if grid else set())
    if grid and style.get("flex-basis", "").endswith("px"):
        allowed |= reference.BORDER | {"overflow-x", "overflow-y"}
    if (style.keys() - allowed or style.get("display", "block") not in ("block", "grid") or
            style.get("align-self", "auto") not in ("auto", "normal", "stretch") or
            layout.nodes[i]["tag"] != "div" or (not grid and layout.children[i]) or
            any(not style.get(axis, "0px").endswith(("px", "%")) for axis in boxes.SIDES)):
        raise ValueError("unsupported flex diagram item")
    grow, shrink = float(style.get("flex-grow", 0)), float(style.get("flex-shrink", 1))
    if grow not in (0, 1) or shrink not in (0, 1):
        raise ValueError("fractional or weighted flex distribution")
    return dict(flex_grow=grow, flex_shrink=shrink)


def fixed_basis(host, layout, i, child):
    # The clip can affect the automatic minimum even with no paint to
    # clip. Reject visible descendants: they require a clipping compositor.
    style, kids = layout.styles[i], layout.children[i]
    if ("height" in host or "min_height" in host or child["flex_grow"] or
            "height" in child or "height_percent" in child or len(kids) != 1 or
            layout.children[kids[0]] or layout.nodes[kids[0]]["tag"] != "div" or
            layout.styles[kids[0]].keys() - {"selected", "height"} or
            not layout.styles[kids[0]].get("height", "").endswith("px")):
        raise ValueError("ambiguous fixed flex basis")
    overflow = {style.get("overflow-" + axis, "visible") for axis in ("x", "y")}
    if len(overflow) != 1 or overflow - {"visible", "clip", "hidden"}:
        raise ValueError("unsupported flex overflow pair")
    # boxes.dimensions has already encoded the computed scrollability.
    layout.styles[i] = {k: v for k, v in style.items() if k not in ("overflow-x", "overflow-y")}


def distribution(host, children, styles):
    if host["column"]:
        if len(children) != 1 or "template" not in children[0]:
            raise ValueError("expected a single grid in a flex column")
        child, style = children[0], styles[0]
        if "height_percent" in child and "height" not in host:
            raise ValueError("unresolved percentage flex basis")
        # With a sole flexible item and no preferred height, 0% either
        # resolves to content (indefinite parent) or grows to fill the line.
        if style.get("flex-basis", "").endswith("px"):
            child["fixed_basis"] = boxes.px(style["flex-basis"])
        elif "flex-basis" in style and (style["flex-basis"] != "0%" or
                                       not child["flex_grow"] or "height" in style):
            raise ValueError("unsupported column flex basis")
        return

    # Either nothing shrinks, or just one item with a nonzero basis
    # shrinks. Do not substitute unscaled factors for weighted shrinkage.
    total, shrinkers = host["main_gap"] * (len(children) - 1), 0
    for box, style in zip(children, styles, strict=True):
        if "flex-basis" in style or box["flex_grow"] or box.get("children"):
            raise ValueError("unsupported row flex basis")
        if "width" not in style and ("template" not in box or
                style.keys() & {"grid-template-columns", "grid-template-areas"}):
            raise ValueError("indefinite flex row item")
        width = box.get("width", host["width"] * box.get("width_percent", 0) / 100)
        total += width
        if box["flex_shrink"] and width:
            shrinkers += 1
            if "template" in box:
                box["probe_auto_min"] = True
    if total > host["width"] and shrinkers > 1:
        raise ValueError("competing flex shrink factors")


def request(nodes, styles, start, flush=False):
    if nodes[start]["parent"] != -1 or nodes[start]["tag"] != "div" or any(
            n["text"].strip(reference.SPACE) for n in nodes[start:]):
        raise ValueError("expected a top-level flex box without text")
    layout = diagram.Diagram(nodes, list(styles))
    indices, items = [start], layout.children[start]
    if not any(styles[i].get("display") == "grid" for i in items):
        raise ValueError("missing direct grid flex item")
    context = container(styles[start], len(items), flush)
    factors = [validate_item(layout, i, styles[i]) for i in items]
    for i in (start, *items):
        layout.styles[i] = {k: v for k, v in styles[i].items() if k not in FLEX}
    children = layout.items(start, indices)
    if indices != list(range(start, len(nodes))):
        raise ValueError("unhandled flex diagram sibling or descendant")
    for child, factor in zip(children, factors, strict=True):
        child.update(factor)
    distribution(context, children, [styles[i] for i in items])
    if "fixed_basis" in children[0]:
        fixed_basis(context, layout, items[0], children[0])
    diagram.decorate(nodes[start], layout.styles[start], context, True)
    diagram.decorate_items(children, layout, start)
    result = case(nodes[start]["line"], "reftest", property="flex-diagram",
                  context=context, children=children)
    if any("texels" in asset for asset in layout.assets):
        result["images"] = layout.assets
    return result
