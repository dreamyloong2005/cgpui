"""Block-flow border controls for RTL cross overflow, and non-scrollable clip."""
from .flow_overflow_boxes import border, native, panels, ranges
from .position_style import PALETTE, px
from .reference_labels import defaults


def _blocks(test, control, font):
    for a, b in zip(test.roots, control.roots, strict=True):
        css, ref = a["style"], b["style"]
        vertical = ref.get("writing-mode") == "vertical-rl"
        inline, block = ("height", "width") if vertical else ("width", "height")
        if (ref.keys() - {"margin", "overflow", "direction", "border", "writing-mode", inline} or
                ref.get("writing-mode", "horizontal-tb") not in ("vertical-rl", "horizontal-tb") or
                css != dict(ref, display="flex", **{"flex-direction": "column"}) or
                ref["direction"] != "rtl" or ref["overflow"] != "auto"):
            raise ValueError("unexpected RTL block control")
        edge = border(ref)[0]
        space = extent = px(ref[inline])
        strips, cursor = [], 0
        for child, panel in zip(a["children"], b["children"], strict=True):
            props = panel["style"]
            pad, color = border(props)
            if (color != "white" or props.keys() - {"border", "width", "height", "direction",
                                                    "writing-mode", "background"} or
                    child["style"]["background"] != props["background"] or panel["children"] or
                    child["text"] != panel["text"]):
                raise ValueError("different strip content")
            length = px(props[inline]) if inline in props else space - 2 * pad
            thick = px(props[block])
            strips.append([edge + space - length - pad, edge + cursor + pad, length, thick])
            extent = max(extent, length + 2 * pad)
            cursor += thick + 2 * pad
        if vertical:  # vertical-rl block progression goes from right to left.
            strips = [[2 * edge + cursor - y - h, x, h, w] for x, y, w, h in strips]
        size = [cursor, space] if vertical else [space, cursor]
        scroll = [cursor, extent] if vertical else [extent, cursor]
        box = native(a, font)
        yield box, [[0, 0, *(n + 2 * edge for n in size)], *strips], ranges(box, size, edge, scroll, (True, True))


def blocks(test, control, browser):
    return panels(_blocks(test, control, defaults(browser)))


def clip(test, control):
    host, = test.roots
    clipped, = host["children"]
    green, = clipped["children"]
    ref, = control.roots
    visible, = ref["children"]
    leaf, = visible["children"]
    css = ref["style"]
    if (host["style"] != css or css.keys() != {"width", "border", "display"} or css["display"] != "flex"
            or visible["style"] or clipped["style"] != {"overflow": "clip"} or leaf["children"] or
            green["style"] != leaf["style"] or leaf["style"].keys() != {"background", "width", "height"}):
        raise ValueError("unsupported clip auto-min control")
    box = native(host)
    edge = border(css)[0]
    width, height = (px(leaf["style"][k]) for k in ("width", "height"))
    root = [0, 0, px(css["width"]) + 2 * edge, height + 2 * edge]
    child = [edge, edge, width, height]
    ink = [dict(fill=None), dict(fill=None, clip=True), dict(fill=PALETTE[green["style"]["background"]])]
    layer = dict(index=0, ink=ink, offset=[0]*4, level=0, floating=False, absolute=False)
    return [dict(kind="flows", comparison="scroll-fixed-controls", boxes=[box], expected=[[root, child, child]]),
            dict(kind="paint", comparison="native-paint-list-rgb", boxes=[box], layers=[layer],
                 expected=[[*child, PALETTE[leaf["style"]["background"]]]])]
