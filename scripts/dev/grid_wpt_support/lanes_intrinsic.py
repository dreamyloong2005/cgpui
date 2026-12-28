"""Intrinsic stacking sizes and independent inherited row-lane measurements."""
import re

from . import boxes, diagram, lanes_nested, reference


def _label(node, style, font, placement=False):
    fields = reference.TEXT | {"background-color", "width", "align-self"}
    fields |= {"border-" + side + "-color" for side in reference.SIDES}
    if placement:
        fields |= {"grid-row-start", "grid-row-end"}
    if (style.keys() - fields or not node["text"].strip() or "image" in node or
            style.get("display", "block") != "block" or style.get("width") != "min-content" or
            style.get("align-self") not in ("start", "center", "end", "baseline", "last baseline") or
            style.get("font-family") != "monospace" or
            any(style.get(k) != font.get(k) for k in ("font-size", "font-family", "line-height"))):
        raise ValueError("expected uniform min-content baseline labels")


def baseline_labels(layout, root, context):
    if not context["lane_rows"] or "width" not in context:
        raise ValueError("expected baseline labels with a definite inline size")
    for child in layout.children[root]:
        if layout.children[child]:
            raise ValueError("expected baseline leaves")
        _label(layout.nodes[child], layout.styles[child], layout.styles[root], placement=True)
    context["lane_label_baselines"] = True


def baseline_reference(nodes, styles, first):
    """Fixed-height flex lines in a column, independent of the tested placements."""
    parent = styles[first]
    if parent.get("display") != "flex" or parent.get("flex-direction") != "column":
        return styles
    fields = reference.TEXT | {"height", "column-gap", "row-gap", "flex-direction"}
    if (parent.keys() - fields - reference.BORDER - {"width", "background-color"} or
            parent.get("height") != "min-content" or nodes[first]["text"].strip() or
            "width" in parent and boxes.px(parent["width"]) <= 0):
        raise ValueError("unsupported intrinsic column reference")
    clean = [dict(s) for s in styles]
    layout = diagram.Diagram(nodes, clean)
    rows = []
    seen = {first}
    for i in layout.children[first]:
        row = clean[i]
        line = layout.children[i]
        if (row.keys() - fields - {"flex-shrink"} or not line or nodes[i]["text"].strip() or
                row.get("display") != "flex" or row.get("flex-direction") != "row-reverse" or
                row.get("flex-shrink") != "0" or boxes.px(row.get("height", "0px")) <= 0):
            raise ValueError("expected an inflexible reverse row")
        seen.add(i)
        rows.append(row["height"])
        del row["flex-shrink"], row["flex-direction"]
        # The explicit min-content widths are also the automatic flex
        # minima. They cannot shrink, even when the row overflows.
        row.update({"display": "grid", "grid-template-rows": row["height"], "justify-content": "end",
                    "grid-template-columns": " ".join(["min-content"] * len(line))})
        for column, child in enumerate(reversed(line), 1):
            seen.add(child)
            _label(nodes[child], clean[child], parent)
            clean[child].update({"grid-row-start": "1", "grid-column-start": str(column)})
    if not rows or seen != set(range(first, len(nodes))):
        raise ValueError("unexpected baseline reference tree")
    del clean[first]["flex-direction"]
    clean[first].update({"display": "grid", "grid-template-rows": " ".join(rows),
                         "grid-template-columns": "minmax(0px, 1fr)"})
    return clean


def validate(style, box, stack, empty):
    # A row lane with an intrinsic inline size packs items at their
    # independent widths. Both min and max use that occupied range;
    # width keywords on the items themselves remain distinct. Block
    # min-content and max-content, like auto, use the natural height.
    if (any(k.endswith("_percent") for k in box) or
            not empty and style.get(stack) == "fit-content" or
            style.get(stack) in ("min-content", "max-content") and
            any(k in style for k in ("min-" + stack, "max-" + stack))):
        raise ValueError("unsupported lane size constraint")


def fixed_block(layout, i, context):
    """A single fixed-size in-flow child contributes its own painted content."""
    style = layout.styles[i]
    if (not context["lane_rows"] or layout.nodes[i]["text"].strip() or
            style.keys() - {"grid-row-start", "grid-row-end", "selected"}):
        raise ValueError("expected a leaf or a lane subgrid")
    indices = []
    child = layout.item(i, indices)
    if "block_r" not in child or len(indices) != 2:
        raise ValueError("expected fixed painted block content")
    diagram.decorate(layout.nodes[i], style, child, False)
    return child


def inherited(layout, root, context):
    style = layout.styles[root]
    rows = context["lane_rows"]
    tracks = style.get("grid-template-rows" if rows else "grid-template-columns", "")
    alternate = "grid-template-columns" if rows else "grid-template-rows"
    # Intrinsic shared tracks must receive the descendants' contributions
    # before placement. Fixed auto-fill tracks are resolved natively.
    project = re.search(r"(?<![-\w])(?:min-content|max-content|auto(?!-fill))\b|\dfr", tracks)
    inline = style.get("display") == "inline-grid-lanes" and "width" not in style
    if project:
        if re.search(r"\b(?:repeat|fit-content)\b", tracks) or "margin-top" in style:
            raise ValueError("unsupported intrinsic lane repetition")
        context["lane_project"] = True
    if (rows and not inline and style.get("width") not in ("min-content", "max-content")
            or style.keys() - lanes_nested.ROOT or alternate in style or "writing-mode" in style
            or not tracks or re.search(r"\b(?:auto-fit|fit-content)\b|%", tracks)
            or any("%" in v for k, v in style.items() if k.startswith("padding-"))
            or "height" in style and "height" not in context):
        raise ValueError("unsupported shared lane size or track list")
    context["lane_nested_rows" if rows else "lane_nested_columns"] = True
    if inline:
        context["lane_shrink_wrap"] = True
    children = [lanes_nested.item(layout, i, 0, rows, bool(project)) for i in layout.children[root]]
    if layout.assets:
        raise ValueError("unsupported nested lane image")
    return children
