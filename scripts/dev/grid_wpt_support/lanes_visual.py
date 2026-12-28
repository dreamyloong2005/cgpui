"""Pair independently laid-out panels of the authenticated intrinsic gallery."""
import re

from . import boxes, diagram, glyph_paint, lanes_diagram, protocol, reference
from .parsing_cases import case

MARGINS = {"margin-left": "15px", "margin-right": "7.5px", "margin-top": "7.5px",
           "margin-bottom": "7.5px"}
COUNTER = {"content": "counter(grid)", "display": "block", "width": "auto",
           "height": "auto", "align": "baseline"}
PAGE = {"max-width": "800px", "height": "570px", "font-size": "15px", "font-family": "monospace",
        "line-height": "15px", "background-color": "rgb(255, 255, 255)", "padding-top": "15px",
        "padding-bottom": "15px", "border-bottom-width": "1px", "border-bottom-style": "solid",
        "border-bottom-color": "rgb(255, 165, 0)"}
PLACEMENT = {"grid-row-start", "grid-row-end", "grid-column-start", "grid-column-end"}


def shell(styles):
    doc, body = styles[0].pop("wrapper", ({}, {}))
    if doc != PAGE or body != PAGE | {k: "0px" for k in MARGINS}:
        raise ValueError("unexpected gallery viewport")


def _leaf(node, style, family, lanes):
    if (style.keys() - reference.TEXT - PLACEMENT - {"width", "height", "min-height", "align-self",
            "justify-self", "writing-mode", "text-orientation", "visibility", "opacity", "background-color"}
            - {"border-"+side+"-color" for side in reference.SIDES} or
            style.get("font-family") != family or style.get("font-size") != "15px" or
            style.get("line-height") != "15px" or not re.fullmatch(r"\d+(?: \d+)*", node["text"].strip()) or
            style.get("display", "block") != "block"):
        raise ValueError("unsupported visual panel leaf")
    css = dict(style)
    hidden = css.pop("visibility", "visible") == "hidden"
    if hidden:
        css.pop("opacity", None)  # A hidden leaf has no paint, but must still contribute.
    if "opacity" in css or "visibility" in style and not hidden:
        raise ValueError("unsupported panel visibility")
    vertical = css.get("writing-mode")
    sideways = css.get("text-orientation")
    if (vertical not in (None, "vertical-lr", "vertical-rl") or
            sideways not in (None, "sideways") or sideways and not vertical or
            lanes and (hidden or "min-height" in css)):
        raise ValueError("unsupported panel writing mode or constraint")
    text = node["text"].strip()
    box = boxes.dimensions(css)
    if family == "monospace":
        font = {k: v for k, v in css.items() if k not in ("writing-mode", "text-orientation")}
        box.update(glyph_paint.label(text, font))
        if vertical:
            box.update(vertical=True, vertical_rl=vertical == "vertical-rl", sideways=bool(sideways))
    else:
        box.update(boxes.text_run(text, css))
    if vertical:
        box["declarations"] += ";writing-mode:" + vertical
    if hidden:
        box["visibility_hidden"] = True
    diagram.decorate(node, css, box, False)
    for key, value in node["visual_units"].items():
        k = key.replace("-", "_")
        multiplier = re.fullmatch(r"([1-9]\d*)ch", value)
        if not multiplier or k not in box or k not in ("height", "width", "min_height"):
            raise ValueError("unresolved visual label length")
        if family == "monospace":
            box.pop(k)
            box["lane_ch_"+k] = int(multiplier[1])
        else:
            box[k] = 15 * int(multiplier[1])
    return box


def _panel(nodes, styles):
    root, s = nodes[0], dict(styles[0])
    display, family = s.get("display"), s.get("font-family")
    if (s.pop("vertical-align", None) != "top" or s.pop("::before", None) != COUNTER or
            any(s.pop(k, None) != v for k, v in MARGINS.items()) or
            family not in ("monospace", "Ahem") or s.get("font-size") != "15px" or
            s.get("line-height") != "15px" or root["text"].strip() or len(nodes) < 2 or
            display not in ("inline-grid-lanes", "inline-grid", "grid-lanes", "grid") or
            s.keys() - lanes_diagram.ROOT):
        raise ValueError("unsupported visual panel root")
    lanes = display in ("inline-grid-lanes", "grid-lanes")
    for k, v in root["visual_units"].items():
        if k not in ("grid-template-rows", "grid-template-columns") or k not in s:
            raise ValueError("unresolved visual track list")
        s[k] = v
    width = 800 - sum(boxes.px(MARGINS[k]) for k in ("margin-left", "margin-right"))
    context = boxes.root_box(s, {"width": f"{width}px"})
    if lanes:
        lanes_diagram.options(s, context, False)
    if family == "monospace":
        context["lane_native_ch"] = True
    else:
        context["ch"] = context["em"]
    diagram.decorate(root, {k: v for k, v in s.items() if k in diagram.FIELDS}, context, True)
    css = ";".join(filter(None, (boxes.template(s), boxes.declarations(s, {"fit-tolerance"}))))
    children = [_leaf(n, leaf, family, lanes) for n, leaf in zip(nodes[1:], styles[1:], strict=True)]
    # A live GridElement measures orthogonal stacking contributions
    # before assignment, then lays out those same labels at used heights.
    if lanes and context["lane_rows"] and any(child.get("vertical") for child in children):
        context["lane_tree"] = True
    return case(root["line"], "reftest", css, context=context, children=children)


def _panels(nodes, styles):
    slots = [i for i, n in enumerate(nodes) if n["tag"] == "grid"]
    if not 1 <= len(slots) <= 32:
        raise ValueError("invalid visual panel count")
    for index in slots:
        end = index+1
        while end < len(nodes) and nodes[end]["parent"] == index:
            end += 1
        yield _panel(nodes[index:end], styles[index:end])


def _shell(nodes, styles):
    # The pinned stylesheet supplies out-of-flow ordinal labels and a
    # decorative section frame. They can only be factored out when the
    # same normal-flow ancestry, struts and wrap opportunities survive.
    for n, css in zip(nodes, styles, strict=True):
        parent = n["parent"]
        if n["tag"] == "section":
            if n["text"].strip() or css.get("float") != "left":
                raise ValueError("unsupported visual section")
            points = n.get("offsets", ())
            if not points:
                raise ValueError("empty visual section")
            yield "section", css, [b > a for a, b in zip(points, points[1:])]
        elif n["tag"] == "grid":
            inline = css.get("display", "").startswith("inline-")
            yield "grid", parent == -1, n.get("gap_before", False), inline, css.get("font-family")


def requests(nodes, styles, ref, ref_styles, name):
    if list(_shell(nodes, styles)) != list(_shell(ref, ref_styles)):
        raise ValueError("different visual gallery contexts")
    result = []
    for left, right in zip(_panels(nodes, styles), _panels(ref, ref_styles), strict=True):
        if (left["context"].get("grid_profile") == right["context"].get("grid_profile") or
                protocol.request(0, left) == protocol.request(0, right)):
            raise ValueError("missing independent native gallery reference")
        left.update(reference=name, reference_case=right, property="lane-frame", frame_index=len(result),
                    intrinsic_gallery=True, backdrop=[])
        right.update(property="lane-frame", intrinsic_gallery=True)
        result.append(left)
    return result
