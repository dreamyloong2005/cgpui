"""Grid Lanes baseline probes: Ahem runs, generated struts and area dimensions."""
from . import boxes, lanes_diagram, viewport
from .measurements import Layout, metrics
from .parsing_cases import case

PREFIX = "grid-lanes/tentative/intrinsic-sizing/grid-lanes-baseline-alignment-affects-intrinsic-size-"
FONT = {"font-family", "font-size", "line-height", "background-color"}
ROOT = FONT | {"display", "selected", "width", "grid-template-rows", "align-items", "fit-tolerance"}
ITEM = FONT | {"width", "height", "padding-top", "padding-bottom", "align-self", "grid-row-start", "grid-row-end"}


def matches(name):
    return name in SHIM or name in (PREFIX + "006.html", PREFIX + "009.html")


def leaf(node, style):
    if (node["parent"] != 0 or style.keys() - ITEM or style.get("font-family", "").lower() != "ahem"
            or style.get("font-size") != style.get("line-height") or "width" not in style):
        raise ValueError("unsupported baseline item")
    child = boxes.dimensions(style)
    text = node["text"].strip()
    if text:
        # Ahem's É has the same advance and alphabetic baseline as X,
        # but its ink differs. Only geometry is checked, never paint.
        if (text not in ("É", "X") or "height" in style or
                style.get("align-self") not in (None, "baseline", "last baseline")):
            raise ValueError("expected one baseline-aligned Ahem glyph")
        child.update(boxes.text_run(text, style))
    elif (style.get("height") != "100%" or style.get("align-self") != "normal" or
          any(k.startswith("padding-") for k in style)):
        raise ValueError("expected an unpadded full-track probe")
    return child


def snapshot(nodes, styles, checks):
    if styles is None:
        raise ValueError("browser lacks grid-lanes CSS cascade support")
    flush = viewport.origin(styles)
    root = styles[0]
    if (nodes[0]["parent"] != -1 or nodes[0]["text"].strip() or
            not 2 <= len(nodes) <= 129 or any(n["tag"] != "div" for n in nodes) or
            root.keys() - ROOT or not root.get("selected") or root.get("display") != "grid-lanes" or
            root.get("align-items") not in ("baseline", "last baseline") or
            not {"width", "grid-template-rows"} <= root.keys()):
        raise ValueError("expected one row-baseline grid-lanes container")
    context = dict(width=boxes.px(root["width"]), lane_baselines=True)
    lanes_diagram.options(root, context, flush)
    items = [leaf(n, s) for n, s in zip(nodes[1:], styles[1:], strict=True)]
    assertions = [a for i, node in enumerate(nodes) for a in checks(node, i, context)]
    if not assertions or any(a["key"] not in ("width", "height") for a in assertions):
        raise ValueError("expected authored baseline box sizes")
    css = boxes.declarations(root, {"display", "align-items", "grid-template-rows", "fit-tolerance"})
    return case(nodes[0]["line"], "geometry", css, context=context, children=items, checks=assertions)


SHIM = {
    "grid-lanes/items/row-minimum-contribution-baseline-shim.html",
    "grid-lanes/items/column-minimum-contribution-baseline-shim-vertical-lr.html",
    "grid-lanes/items/column-minimum-contribution-baseline-shim-vertical-rl.html",
}
FRAME = {"selected", "display", "position", "margin-bottom", "width", "height", "font-size"}
GENERATED = {"::before", "background-color", "writing-mode", "font-size"}
AREA = {"position", "z-index", "background-color", "font-size", "grid-column-start",
        "grid-column-end", "grid-row-start", "grid-row-end", "left", "top", "right", "bottom"}


def shims(nodes, styles, checks):
    if styles is None:
        raise ValueError("browser lacks grid-lanes CSS cascade support")
    viewport.origin(styles)
    layout = Layout(nodes, styles)
    if (len(nodes) != len(styles) or any(n["tag"] != "div" or n["text"].strip() for n in nodes) or
            not layout.active):
        raise ValueError("expected independent shim probes")
    for root, style in enumerate(styles):
        if not style.get("selected"):
            if nodes[root]["parent"] < 0 and (style or metrics(nodes[root]) or layout.children[root]):
                raise ValueError("expected an inert log block")
            continue
        cols = "grid-template-columns" in style
        axis = "grid-template-columns" if cols else "grid-template-rows"
        align = "justify-items" if cols else "align-items"
        if (style.keys() - FRAME - {axis, align} or style.get(align) != "baseline" or
                style.get("display") != "grid-lanes" or style.get("position") != "relative" or
                style.get("font-size") != "0px" or nodes[root]["parent"] != -1 or
                len(layout.children[root]) != 3 or not {axis, "width", "height"} <= style.keys()):
            raise ValueError("expected a relative baseline grid")
        context = dict(width=boxes.px(style["width"]), height=boxes.px(style["height"]),
                       lane_baselines=True, grid_profile=1, lane_rows=not cols)
        *items, probe = layout.children[root]
        padding = {"padding-left", "padding-right"} if cols else {"padding-top", "padding-bottom"}
        modes = ("vertical-rl", "vertical-lr") if cols else (None,)
        for i in items:
            if (styles[i].keys() - GENERATED - padding or styles[i].get("writing-mode") not in modes or
                    not {"width", "height", "align"} <= styles[i].get("::before", {}).keys()
                    or layout.children[i]):
                raise ValueError("unsupported baseline strut")
        area = styles[probe]
        if (area.get("position") != "absolute" or area.keys() - AREA or layout.children[probe] or
                any(area.get(side) != "0px" for side in ("left", "top", "right", "bottom"))):
            raise ValueError("expected a full-area absolute probe")
        indices = [root]
        children = [layout.item(n, indices) for n in layout.children[root]]
        assertions = [a for j, i in enumerate(indices) for a in checks(nodes[i], j, context)]
        if not assertions:
            raise ValueError("missing shim measurement")
        yield case(nodes[root]["line"], "geometry", boxes.declarations(style, {"display", axis, align}),
                   context=context, children=children, checks=assertions)
