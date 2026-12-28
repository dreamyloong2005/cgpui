"""Shared lane trees measured only after native track assignment."""
import re

from . import boxes, diagram, reference

PLACEMENT = {"grid-row-start", "grid-row-end", "grid-column-start", "grid-column-end"}
ROOT = (reference.TEXT | reference.BORDER | {"padding-" + side for side in reference.SIDES} |
        {"background-color", "grid-template-rows", "grid-template-columns", "grid-template-areas",
         "fit-tolerance", "row-gap", "column-gap", "width", "height", "position", "background-clip"})
SHARED = (ROOT - {"background-clip"}) | PLACEMENT | {"direction", "writing-mode", "box-sizing"}
LEAF = (PLACEMENT | reference.TEXT | reference.BORDER | {"width", "height", "background-color",
        "position", "direction"} | {"margin-" + side for side in reference.SIDES})


def units(styles, root, request):
    """Pass only authored ch counts, never browser font advances."""
    clean = [{k: v for k, v in s.items() if k not in ("native-width-ch", "native-columns-ch")}
             for s in styles]
    result = request(clean)
    result["context"]["lane_native_ch"] = True

    def walk(children):
        for child in children:
            yield child
            yield from walk(child.get("children", ()))

    for style, child in zip(styles[root+1:], walk(result["children"]), strict=True):
        if "native-width-ch" not in style and "native-columns-ch" not in style:
            continue
        if (style.get("font-family") != "monospace" or
                style.get("font-size") != styles[root].get("font-size") or
                style.keys() & {"box-sizing", "writing-mode", "min-width", "max-width"}):
            raise ValueError("mixed native ch styles")
        if "native-width-ch" in style:
            if not child.get("paint_label") or "width" not in child or style["native-width-ch"] <= 0:
                raise ValueError("expected a monospace label width")
            del child["width"]
            child["lane_ch_width"] = style["native-width-ch"]
        if "native-columns-ch" in style and "template" not in child:
            raise ValueError("expected subgrid ch columns")
    return result


def _absolute(node, style):
    fields = reference.TEXT | {"grid-column-start", "grid-column-end", "direction",
                               "position", "height", "left", "right", "top", "background-color"}
    if (style.keys() - fields or style.get("position") != "absolute" or
            style.get("display", "block") != "block" or node["text"].strip() or "image" in node or
            style.get("left") != "0px" or style.get("right") != "0px" or
            boxes.px(style.get("height", "0px")) <= 0 or "top" not in style or
            boxes.px(style["top"]) < 0):
        raise ValueError("expected an absolute stretch across positioned columns")
    box = boxes.dimensions(style)
    diagram.decorate(node, style, box, False)
    return box


def positioned_reference(nodes, styles, first):
    # With a single static Grid child and a final out-of-flow leaf whose
    # offsets are explicit, the root supplies the grid lines and both
    # inset origins. Keep the static subgrid and preserve paint order.
    if (len(nodes) != first + 3 or styles[first].get("position") != "relative" or
            styles[first].get("display") != "grid" or nodes[first+1]["parent"] != first or
            nodes[-1]["parent"] != first+1 or styles[-1].get("position") != "absolute"):
        return nodes
    child = styles[first+1]
    if (child.keys() - SHARED or "position" in child or child.get("display") != "grid" or
            not child.get("grid-template-columns", "").startswith("subgrid") or
            nodes[first+1]["text"].strip() or "writing-mode" in child):
        return nodes
    _absolute(nodes[-1], styles[-1])
    return [*nodes[:-1], dict(nodes[-1], parent=first)]


def _leaf(node, style, rows):
    if "aspect-ratio" in style:
        ratio = re.fullmatch(r"(\d+(?:\.\d+)?) / (\d+(?:\.\d+)?)", style["aspect-ratio"])
        return (ratio and min(map(float, ratio.groups())) > 0 and not node["text"].strip() and
                not style.keys() - PLACEMENT - reference.TEXT - {
                    "aspect-ratio", "min-width", "min-height", "background-color"} and
                style.get("min-width") == style.get("min-height") == "0px")
    if (style.keys() - LEAF or style.get("position") not in (None, "relative") or
            "direction" in style and node["text"].strip() or
            "width" in style and boxes.px(style["width"]) <= 0):
        return False
    if rows and style.get("height") == "100%":
        return (not node["text"].strip() and "width" in style and
                not any(k.startswith(("border-", "margin-")) for k in style))
    return (not any(boxes.px(style[k]) < 0 for k in style if k.startswith("margin-")) and
            ("height" not in style or boxes.px(style["height"]) > 0))


def _shared(layout, i, depth, rows, project):
    node, style = layout.nodes[i], layout.styles[i]
    vertical = style.get("writing-mode") == "vertical-lr"
    shared = "grid-template-rows" if rows != vertical else "grid-template-columns"
    other = "grid-template-columns" if rows != vertical else "grid-template-rows"
    axis, stack = ("height", "width") if rows else ("width", "height")
    if (style.keys() - SHARED - {"min-" + stack, "margin-top"} or node["text"].strip() or
            other in style or axis in style or style.get("position") not in (None, "relative") or
            "margin-top" in style and (not rows or project or vertical or
                "writing-mode" in layout.styles[node["parent"]] or
                not re.fullmatch(r"\d+(?:\.\d+)?%", style["margin-top"])) or
            any("%" in v for k, v in style.items() if k.startswith("padding-")) or
            not style.get(shared, "").startswith("subgrid") or
            style.get("writing-mode") not in (None, "vertical-lr") or
            style.get("min-" + stack, "0px") != "0px" or
            any(k in style and boxes.px(style[k]) < 0 for k in (stack, "row-gap", "column-gap"))):
        raise ValueError("unsupported inherited lanes style")
    box = boxes.dimensions(style)
    children = layout.children[i]
    if any(layout.styles[j].get("position") == "absolute" for j in children):
        owner = node["parent"]
        local = style.get("position") == "relative"
        if (depth or rows or vertical or project or len(children) != 1 or layout.children[children[0]] or
                len(layout.children[owner]) != 1 or "height" not in box or
                not local and layout.styles[owner].get("position") != "relative"):
            raise ValueError("expected a single directly positioned column subgrid")
        j = children[0]
        box.update(lane_local_abs=local, lane_outer_abs=not local,
                   children=[_absolute(layout.nodes[j], layout.styles[j])])
    else:
        box["children"] = [item(layout, child, depth+1, rows, project) for child in children]
    box.update(template=boxes.declarations(style, boxes.GRID | {"fit-tolerance"}), lane_inherited=True)
    diagram.decorate(node, {k: v for k, v in style.items() if k != "fit-tolerance"}, box, False)
    return box


def item(layout, i, depth, rows, project):
    node, style = layout.nodes[i], layout.styles[i]
    if depth > 5 or "image" in node:
        raise ValueError("deep or replaced lane subgrid")
    if style.get("display") == "grid-lanes":
        return _shared(layout, i, depth, rows, project)
    ordinary = style.get("display") == "grid"
    if ordinary:
        shared = "grid-template-rows" if rows else "grid-template-columns"
        if (not style.get(shared, "").startswith("subgrid") or
                style.keys() & {"writing-mode", "position", "align-self", "justify-self"} or
                node["text"].strip() or any(layout.children[j] for j in layout.children[i])):
            raise ValueError("expected a terminal ordinary shared grid")
    elif layout.children[i] or style.get("display", "block") != "block" or not _leaf(node, style, rows):
        raise ValueError("unsupported inherited lane leaf")
    box = layout.item(i, [])
    diagram.decorate(node, style, box, False)
    if ordinary:
        diagram.decorate_items(box["children"], layout, i)
    return box
