"""Static Level 3 paint fixtures: native lane tracks vs independent match diagrams."""
import re

from . import boxes, diagram, glyph_paint, lanes_flex_reference, lanes_intrinsic, lanes_nested, reference
from .parsing_cases import case

SIZING = reference.TEXT | {"width", "height", "box-sizing", "background-color"}
EDGES = reference.BORDER | {"padding-" + k for k in reference.SIDES}
ROOT = SIZING | EDGES | boxes.GRID | {"background-clip", "fit-tolerance", "grid-lanes-direction", "grid-lanes-pack",
                                      "position", "min-width", "max-width", "min-height", "max-height"}
MARGINS = {"margin-" + k for k in reference.SIDES}
ITEM = SIZING | EDGES | MARGINS | {"min-width", "min-height", "max-width", "max-height", "z-index", "order", "position",
                         *reference.SIDES, "grid-column-start", "grid-column-end",
                         "grid-row-start", "grid-row-end", "justify-self", "align-self", "direction"}
LENGTH = r"(-?\d+(?:\.\d+)?px)"
TRANSLATE = re.compile(r"translate\(" + LENGTH + r"(?:, *" + LENGTH + r")?\)")


def verify_css(data):
    # CSSOM discards obsolete draft syntax. Do not accidentally exercise
    # the initial direction instead of a reversal in an older fixture.
    css = "\n".join([data["css"], *(n["attrs"].get("style", "") for n in data["nodes"])])
    if re.search(r"\bgrid-auto-flow\s*:[^;{}]*(?:row|column)-reverse\b", css, re.I):
        raise ValueError("obsolete grid-auto-flow reversal")


def options(style, box, flush, empty=False):
    orientation = style.get("grid-lanes-direction", "normal").split()
    fill = "fill-reverse" in orientation
    for keyword in ("track-reverse", "fill-reverse"):
        if keyword in orientation:
            orientation.remove(keyword)
    if orientation == ["normal"]:
        if "reverse" in style.get("grid-lanes-direction", ""):
            raise ValueError("normal cannot be reversed")
        rows = "grid-template-rows" in style and "grid-template-columns" not in style
    elif orientation in (["row"], ["column"]):
        rows = orientation == ["row"]
    else:
        raise ValueError("unsupported grid-lanes direction")
    axis = "height" if rows else "width"
    stack = "width" if rows else "height"
    if fill and ("min-" + stack in style or "max-" + stack in style):
        raise ValueError("clamped reverse stacking extent")
    lanes_intrinsic.validate(style, box, stack, empty)
    if axis not in box:
        box["lane_intrinsic"] = True
    if style.get(axis) == "fit-content":
        if rows or any(key.startswith(("border-", "padding-", "min-", "max-")) for key in style):
            raise ValueError("unsupported lane fit-content constraint")
        box["max_width"] = 800 if flush else 784
    # Older row-lane tests explicitly select column-major traversal.
    # Only admit that hint when the lane axis independently agrees.
    flow = style.get("grid-auto-flow", "row")
    if (flow not in ("row", "dense", "row dense") and not (flow == "column" and rows)
            or style.get("grid-lanes-pack") not in (None, "dense")):
        raise ValueError("unsupported grid-lanes auto-flow")
    if (style.get("justify-content" if rows else "align-content", "normal") not in ("start", "normal")
            and ("min-" + stack in style or "max-" + stack in style)):
        raise ValueError("clamped stacking axis alignment")
    boxes.px(style.get("column-gap" if rows else "row-gap", "0px"))
    # The host needs the axis for measuring the children. Fit tolerance,
    # reversal and packing are resolved by the native Level 3 parser.
    box.update(grid_profile=1, lane_rows=rows)


def replaced(node, style, rows):
    """A verified opaque bitmap, sized in the grid axis only."""
    asset = node["image"]
    axis = "height" if rows else "width"
    minimum = "min-" + axis
    if (node["tag"] != "img" or asset.keys() != {"image_width", "image_height", "image_r",
                                               "image_g", "image_b"} or
            style.keys() - {axis, minimum, "overflow-x", "overflow-y", "aspect-ratio", "selected"} or
            any(style.get("overflow-" + k) != "clip" for k in "xy") or
            style.get(axis) != "100%" or style.get("aspect-ratio") !=
            f'auto {asset["image_width"]} / {asset["image_height"]}'):
        raise ValueError("unsupported grid-lanes image style")
    child = boxes.dimensions(style)
    diagram.decorate(node, style, child, False)
    return child


def request(nodes, styles, root, flush, parent=None):
    if any("native-width-ch" in s or "native-columns-ch" in s for s in styles):
        return lanes_nested.units(styles, root, lambda clean: request(nodes, clean, root, flush, parent))
    style = styles[root]
    if style.get("display") not in ("grid-lanes", "inline-grid-lanes"):
        raise ValueError("expected a top-level grid-lanes container")
    if (style.keys() - ROOT or style.get("position") not in (None, "relative") or
            style.keys() & {"writing-mode", "text-orientation"} or
            any("baseline" in v for k, v in style.items() if k.endswith("-items"))):
        raise ValueError("unsupported grid-lanes container style")
    if any("subgrid" in style.get("grid-template-" + k, "") for k in ("rows", "columns")):
        raise ValueError("subgridded lane container")
    if (len(nodes)-root > 129 or any(n["parent"] == -1 for n in nodes[root+1:])
            or "image" in nodes[root] or nodes[root]["text"].strip(reference.SPACE)):
        raise ValueError("expected a single grid-lanes container with direct leaves")
    context = boxes.root_box(style, parent or ({"width": "800px"} if flush else {}))
    options(style, context, flush, empty=root == len(nodes)-1)
    diagram.decorate(nodes[root], {k: v for k, v in style.items() if k in diagram.FIELDS}, context, True)
    children = []
    layout = diagram.Diagram(nodes, styles)
    plain = all("image" not in nodes[i] and styles[i].get("display", "block") == "block"
                for i in layout.children[root])
    direct = layout.children[root]
    if any("baseline" in styles[i].get("align-self", "") for i in direct):
        lanes_intrinsic.baseline_labels(layout, root, context)
    if any(styles[i].get("display") == "grid-lanes" for i in direct):
        children = lanes_intrinsic.inherited(layout, root, context)
        direct = []
    for i in direct:
        node, item = nodes[i], styles[i]
        if item.get("display") == "grid":
            # Sharing is physical: an orthogonal child shares its local
            # rows with a parent's columns, and vice versa.
            vertical = item.get("writing-mode", "horizontal-tb") != "horizontal-tb"
            axis = "rows" if context["lane_rows"] != vertical else "columns"
            stack = "width" if context["lane_rows"] else "height"
            if (not item.get("grid-template-" + axis, "").startswith("subgrid") or
                    item.keys() & {"position", "align-self", "justify-self"} or
                    (stack in item and not item[stack].endswith("px"))):
                raise ValueError("expected a grid sharing the lane axis with auto or fixed stacking size")
            indices = []
            child = layout.item(i, indices)
            diagram.decorate(node, item, child, False)
            diagram.decorate_items(child["children"], layout, i)
            if layout.assets:
                raise ValueError("nested lane image")
            children.append(child)
            continue
        if layout.children[i]:
            children.append(lanes_intrinsic.fixed_block(layout, i, context))
            continue
        if "image" in node:
            children.append(replaced(node, item, context["lane_rows"]))
            continue
        align = "align" if context["lane_rows"] else "justify"
        alignment = item.get(align + "-self", style.get(align + "-items", "normal"))
        if (item.keys() - ITEM - {"visibility"} or item.get("display", "block") != "block" or
                "baseline" in alignment and not context.get("lane_label_baselines") or
                item.get("direction") != style.get("direction") or
                (not plain and alignment not in ("normal", "stretch") and
                 ("height" if context["lane_rows"] else "width") not in item) or
                item.get("position") not in (None, "relative") or
                any({a, b} <= item.keys() for a, b in boxes.SIDES.values()) or
                any(k.startswith("padding-") and "%" in v for k, v in item.items())):
            raise ValueError("unsupported grid-lanes leaf")
        child = boxes.dimensions(item)
        axis = "height" if context["lane_rows"] else "width"
        cross = "width" if context["lane_rows"] else "height"
        negative = {k[7:] for k in item.keys() & MARGINS
                    if item[k] != "auto" and boxes.px(item[k]) < 0}
        if negative and (negative.difference(boxes.SIDES[cross]) or cross not in child or
                         {"min-" + cross, "max-" + cross} & item.keys()):
            raise ValueError("signed lane margin extent")
        if (alignment not in ("normal", "stretch") and axis not in item or
                item.keys() & {"max-width", "max-height"} or
                any(item.get(k) == "auto" for k in MARGINS) or
                cross + "_percent" in child or
                any(item.get(k) in ("min-content", "max-content", "fit-content", "stretch")
                    for k in boxes.SIDES)):
            if not plain:
                raise ValueError("expected plain lane measurements")
            context["lane_flow"] = True
        if any("min-" + axis in item and "min_" + axis not in child for axis in boxes.SIDES):
            raise ValueError("indefinite grid-lanes minimum")
        text = node["text"].strip(reference.SPACE)
        if text:
            child.update(boxes.text_run(text, item) if item.get("font-family", "").lower() == "ahem"
                         else glyph_paint.label(text, item))
        if cross + "_percent" in child and cross not in context:
            raise ValueError("indefinite percentage in stacking axis")
        diagram.decorate(node, item, child, False)
        children.append(child)
    props = {**style, "fit-tolerance": style.get("fit-tolerance", "normal")}
    if "dense" in style.get("grid-auto-flow", ""):
        props.setdefault("grid-lanes-pack", "dense")
    lane_fields = {"grid-lanes-direction", "fit-tolerance", "grid-lanes-pack"}
    grid = boxes.template(style)
    css = ";".join(filter(None, (grid, boxes.declarations(props, lane_fields))))
    return case(nodes[root]["line"], "reftest", css, context=context, children=children)


def match_request(nodes, styles, first, flush):
    """Resolve only single static pixel shifts after independent Grid layout."""
    if any("native-width-ch" in s or "native-columns-ch" in s for s in styles):
        return lanes_nested.units(styles, first, lambda clean: match_request(nodes, clean, first, flush))
    if styles[first]["display"] in ("grid-lanes", "inline-grid-lanes"):
        return request(nodes, styles, first, flush)
    if lanes_flex_reference.matches(nodes, styles, first):
        return lanes_flex_reference.request(nodes, styles, first, flush)
    nodes = lanes_nested.positioned_reference(nodes, styles, first)
    clean = [dict(s) for s in styles]
    # fit-tolerance does not apply to ordinary Grid.
    clean[first].pop("fit-tolerance", None)
    shifts = {}
    for index in range(first+1, len(clean)):
        style = clean[index]
        if "transform" not in style:
            continue
        move = TRANSLATE.fullmatch(style.pop("transform"))
        if not move or "position" in style or any(node["parent"] != first for node in nodes[first+1:]):
            raise ValueError("expected a translated static Grid leaf")
        shifts[index-first-1] = (boxes.px(move[1]), boxes.px(move[2] or "0px"))
    result = diagram.request(nodes, clean, first, flush=flush)
    for i, (x, y) in shifts.items():
        result["children"][i].update(translate_x=x, translate_y=y, stack_level_zero=True)
    return result


def visible(rectangles):
    # After sampling has validated the entire stream, prove that there
    # is a visible non-white pixel independently of edge quantization.
    if any(rect[4:] == [255, 255, 255] for rect in rectangles):
        return False
    return any(min(x + w, 800) - max(0, x) >= 2 and min(y + h, 600) - max(0, y) >= 2
               for x, y, w, h, *_ in rectangles)
