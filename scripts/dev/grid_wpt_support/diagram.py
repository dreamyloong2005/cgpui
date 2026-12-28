"""Build a native Grid paint request, never using the match file's geometry."""
import re

from . import block_content, boxes, formatting_context, glyph_paint, reference, relative_item, table_diagrams
from .measurements import Layout
from .parsing_cases import case

SIDES = reference.SIDES
FIELDS = (boxes.GRID | boxes.ITEM | reference.BLOCK |
          {"background-clip", "min-width", "min-height", "max-width", "max-height", "right", "bottom",
           "z-index", "vertical-align", "word-break"} | {"margin-" + key for key in SIDES})


def put_color(box, name, ink):
    if ink:
        box.update(zip((name + "_" + c for c in "rgb"), ink, strict=True))


def stroke(box, style, root):
    current = None
    for side in SIDES:
        key = "border-" + side
        width = boxes.px(style.get(key + "-width", "0px"))
        if not width:
            continue
        ink = reference.color(style.get(key + "-color", style.get("color", "rgb(0, 0, 0)")))
        if style.get(key + "-style") != "solid" or not ink or current and ink != current:
            raise ValueError("non-solid or multicolor border")
        current = ink
        box["border_" + side] = width
        if root:
            axis = "width" if side in boxes.SIDES["width"] else "height"
            for key in ("min_" + axis, "max_" + axis):
                if key in box:
                    box[key] += width
    put_color(box, "stroke", current)


def decorate(node, style, box, root):
    style = formatting_context.overflow_style(style, box, root)
    # A hidden text leaf still sizes its track; descendants may override visibility.
    if (style.get("visibility") == "hidden" and not root and box.get("paint_label")
            and "image" not in node and "children" not in box and not node.get("offsets")):
        box["visibility_hidden"] = True
        style = {k: v for k, v in style.items() if k != "visibility"}
    if "image" in node:
        if node["tag"] == "canvas" and node["image"].get("image_canvas"):
            if node["image"].keys() != {"image_width", "image_height", "image_canvas"}:
                raise ValueError("ambiguous canvas bitmap")
            box["image_canvas"] = True
        elif "texels" in node["image"]:
            box["image_texels"] = True
        elif "image_r" in node["image"]:
            box.update(node["image"])
        else:
            raise ValueError("unsupported image samples")
        style = {k: v for k, v in style.items()
                 if not (k in ("overflow-x", "overflow-y") and v == "clip")}
    # fit-tolerance applies to grid lanes, not ordinary nested grids.
    if style.get("display") in ("grid", "inline-grid") and "fit-tolerance" in style:
        style = {k: v for k, v in style.items() if k != "fit-tolerance"}
    if unknown := style.keys() - FIELDS:
        raise ValueError("unsupported diagram style: " + ", ".join(sorted(unknown)))
    if "z-index" in style:
        box["z"] = int(style["z-index"])
    if style.get("position") == "relative" or box.get("z") == 0:
        box["stack_level_zero"] = True
    stroke(box, style, root)
    if "template" in box:
        # boxes.dimensions() folds non-root borders into padding. Native
        # Grid containers have a distinct padding edge for abspos items.
        for side in SIDES:
            if "border_" + side in box:
                box["padding_" + side] -= box["border_" + side]
    color = reference.color(style.get("background-color", "transparent"))
    if "background-clip" in style:
        if (not root or node["parent"] != -1 or style["background-clip"] != "content-box"
                or not color or "image" in node or style.get("display") not in
                ("grid", "inline-grid", "grid-lanes", "inline-grid-lanes")):
            raise ValueError("unsupported diagram background-clip")
        put_color(box, "content_fill", color)
    else:
        put_color(box, "fill", color)
    if (root or "image" in node) and any(
            "margin-" + side in style and (root or style["margin-" + side] != "auto")
            for side in SIDES):
        raise ValueError("margin on painted box")
    text = node["text"].strip(reference.SPACE)
    if text and box.get("paint_label"):
        if "default_family" in node and "font-family" not in style:
            box["default_family"] = node["default_family"]
        put_color(box, "ink", reference.color(style.get("color", "rgb(0, 0, 0)")))
        if "ink_r" not in box:
            raise ValueError("non-opaque native text")
        return
    if text:
        if (not re.fullmatch(r"[A-Za-z0-9]+(?:,?[ \t\n\r\f]+[A-Za-z0-9]+)*!?", text) or
                style.get("font-family", "").lower() != "ahem" or
                box.get("line_height") != boxes.px(style.get("font-size", "16px")) or
                style.get("writing-mode") not in (None, "vertical-lr", "vertical-rl") or
                "direction" in style or not box.get("space_width") or len(text.split()) > 64):
            raise ValueError("unsupported diagram text")
        if "word-break" in style:
            if (style["word-break"] != "break-all" or not text.isalpha() or len(text) > 64):
                raise ValueError("unsupported diagram word break")
            box.update(break_all=True, min_content=box["space_width"])
            box.update({f"word_{i}": box["space_width"] for i in range(len(text))})
        put_color(box, "glyph", reference.color(style.get("color", "rgb(0, 0, 0)")))


def decorate_items(children, layout, parent):
    for box, i in zip(children, layout.children[parent], strict=True):
        decorate(layout.nodes[i], layout.styles[i], box, False)
        if "template" in box or box.get("block_anchor") or box.get("item_position_host"):
            decorate_items(box["children"], layout, i)


class Diagram(Layout):
    def __init__(self, nodes, styles, containing=None):
        super().__init__(nodes, styles)
        self.containing = containing
        self.assets = []

    def item(self, n, indices):
        if self.styles[n].get("display") == "table":
            return table_diagrams.fixed_item(self, n, indices)
        style, node = self.styles[n], self.nodes[n]
        if positioned := relative_item.request(self, n, indices):
            return positioned
        if not self.children[n] and "writing-mode" in style:
            vertical = glyph_paint.vertical_leaf(node, style, self.styles[node["parent"]])
            if vertical is not None:
                indices.append(n)
                return vertical
        if (not self.children[n] and node["text"].strip(reference.SPACE) and
                style.get("display", "block") == "block" and "image" not in node and
                style.get("font-family", "").lower() != "ahem"):
            indices.append(n)
            box = boxes.dimensions(style)
            if box.get("absolute") and "position" not in self.styles[node["parent"]]:
                self.external_context(n, box)
            return box | glyph_paint.label(node["text"], style)
        box = super().item(n, indices)
        if "image_width" in box:
            self.assets.append(self.nodes[n]["image"])
        if self.children[n] and "template" not in box:
            block_content.attach(self, n, box, indices)
        return box

    def external_context(self, n, box):
        if self.containing and self.nodes[n]["parent"] == 0:
            box.update(self.containing)
            return
        fixed = ({"width", "height"} <= box.keys() or "image" in self.nodes[n] and
                 not self.styles[n].keys() & {"width", "height", "min-width", "min-height",
                                              "max-width", "max-height", "aspect-ratio"})
        if (self.containing or self.nodes[self.nodes[n]["parent"]]["parent"] != -1 or not fixed or
                any(side in self.styles[n] for side in SIDES)):
            raise ValueError("external containing block with unknown offsets")
        box["viewport_cb"] = True


def paired_margins(styles, start, reference_styles, first, flush):
    # Native diagrams use the root border corner as their local origin.
    # Only remove an identical translation after matching captions.
    roots = styles[start], reference_styles[first]
    fields = {"margin-" + side for side in SIDES}
    if not any(s.keys() & fields for s in roots) or any(s.get("display") != "grid" for s in roots):
        return styles, reference_styles
    for key in fields:
        a, b = (s.get(key, "0px") for s in roots)
        if a != b or boxes.px(a) < 0 or not float(boxes.px(a)).is_integer():
            raise ValueError("different or non-integral diagram margins")
    result = []
    for css, i in ((styles, start), (reference_styles, first)):
        root = {k: v for k, v in css[i].items() if k not in fields}
        if root.keys() & {"float", "writing-mode", "direction"}:
            raise ValueError("unsupported outer margin context")
        if "width" not in root:
            width = boxes.root_box(css[i], {"width": "800px" if flush else "784px"})["width"]
            root["width"] = f"{width}px"
        result.append([*css[:i], root, *css[i+1:]])
    return result


def request(nodes, styles, root, containing=None, *, flush=False, parent=None, diagram_type=Diagram):
    cell = styles[root].get("display") == "table-cell"
    if cell:
        if containing or parent:
            raise ValueError("table-cell with an external host")
        root = table_diagrams.cell_grid(nodes, styles, root)
    style = styles[root]
    if style.get("display") not in ("grid", "inline-grid"):
        raise ValueError("expected a top-level grid")
    if style.get("position", "static") not in ("static", "relative"):
        raise ValueError("positioned top-level diagram")
    if any(node["parent"] == -1 for node in nodes[root+1:]):
        raise ValueError("multiple top-level diagrams")
    layout = diagram_type(nodes, styles, containing)
    context = boxes.root_box(style, parent or ({"width": "800px"} if flush else {}))
    if cell:
        # An anonymous table takes the Grid's native intrinsic inline size.
        context.pop("width", None)
        context["table_cell"] = True
    if style.get("position") == "relative":
        for key, start, end in (("shift_x", "left", "right"), ("shift_y", "top", "bottom")):
            if start in style and end in style:
                raise ValueError("overconstrained relative offset")
            context[key] = boxes.px(style[start]) if start in style else -boxes.px(style.get(end, "0px"))
    indices = [root]
    children = layout.items(root, indices)
    if indices != list(range(root, len(nodes))):
        raise ValueError("non-grid paint descendant")
    decorate(nodes[root], style, context, True)
    decorate_items(children, layout, root)
    result = case(nodes[root]["line"], "reftest", boxes.template(style),
                  context=context, children=children)
    if any("texels" in asset for asset in layout.assets):
        result["images"] = layout.assets
    return result
