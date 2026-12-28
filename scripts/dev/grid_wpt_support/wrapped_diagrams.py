"""Paint a single Grid in an independently sized, unadorned block."""
import re

from . import backdrop, boxes, diagram, float_diagrams, protocol, reference
from .parsing_cases import case

SIZE = {"width", "height"}
BLOCK = SIZE | {"background-color", "selected"}
GRID = ("grid", "inline-grid")


def _lines(nodes, styles, start, name, ink, flush):
    # The preceding block paints first. A negative top margin moves the
    # Grid back over it; the reference never provides a track or line size.
    _, advance, back = _block(nodes[start], styles[start])
    i = start+1
    root = dict(styles[i])
    y = advance + reference.length(root.pop("margin-top", "0px"))
    tracks = root.get("grid-template-columns", "").split()
    if (root.get("display") != "grid" or root.keys() - {"display", "grid-template-columns", "selected"} or
            not tracks or len(tracks) != len(nodes)-i-1 or any(reference.length(t) <= 0 for t in tracks) or
            nodes[i]["text"].strip(reference.SPACE) or nodes[i]["tag"] != "div" or not 0 <= y < advance):
        raise ValueError("expected a single overlaid Grid row")
    fields = {"color", "selected", "background-color", "native-first-line"}
    fields.update("border-"+side+"-color" for side in reference.SIDES)
    children = []
    for node, style in zip(nodes[i+1:], styles[i+1:], strict=True):
        text = node["text"].strip(reference.SPACE)
        if (node["parent"] != i or node["tag"] != "div" or node.get("has_comment") or
                not re.fullmatch(r"[a-zA-Z]{1,48}", text) or style.keys() - fields or
                style.get("color") != "rgba(0, 0, 0, 0)"):
            raise ValueError("expected transparent unbreakable first-line text")
        item = dict(text_em=16, paint_first_line=True)
        item.update({f"text_char_{j}": ord(c) for j, c in enumerate(text)})
        if "native-first-line" in style:
            item["first_line"] = reference.length(style["native-first-line"])
        diagram.put_color(item, "fill", reference.color(style.get("background-color", "")))
        children.append(item)
    if not any(child.get("first_line", 0) >= 32 for child in children):
        raise ValueError("expected a first line taller than the default strut")
    context = boxes.root_box(root, {"width": "800px" if flush else "784px"}) | {"shift_y": y}
    return case(nodes[i]["line"], "reftest", boxes.template(root), context=context, children=children,
                reference=name, backdrop=back, expected_rectangles=ink, held_tile=0)


def _relative(nodes, styles, start, name, ink):
    # A preceding painted block participates in flow. The relative
    # grandchild's percentage must resolve against its *actual* native
    # containing block, not the authored height of that preceding box.
    _, advance, back = _block(nodes[start], styles[start])
    i = start+1
    if len(nodes) != i+3:
        raise ValueError("expected one relative grandchild")
    root, child, leaf = styles[i:]
    if (root.get("display") != "grid" or root.keys() - SIZE - {"display", "selected"} or
            not SIZE <= root.keys() or child.keys() - {"selected"} or
            leaf.keys() - {"position", "top", "bottom", "height", "background-color", "selected"} or
            leaf.get("position") != "relative" or len(leaf.keys() & {"top", "bottom"}) != 1 or
            not re.fullmatch(r"-?\d+%", leaf.get("top", leaf.get("bottom"))) or
            reference.length(leaf.get("height", "")) <= 0 or
            [n["parent"] for n in nodes[i:]] != [-1, i, i+1] or
            any(n["tag"] != "div" or "image" in n or n["text"].strip(reference.SPACE) for n in nodes[i:])):
        raise ValueError("unsupported relative grandchild")
    item = boxes.dimensions(leaf)
    diagram.decorate(nodes[-1], leaf, item, False)
    item["width_percent"] = 100
    context = boxes.root_box(root, {}) | {"shift_y": advance}
    return case(nodes[i]["line"], "reftest", boxes.template(root), context=context,
                children=[dict(relative_host=True, children=[item])],
                reference=name, backdrop=back, expected_rectangles=ink, held_tile=0)


def _block(node, s):
    if (node["tag"] != "div" or node["parent"] != -1 or node["text"].strip(reference.SPACE)
            or "image" in node or s.keys() - BLOCK or not SIZE <= s.keys()):
        raise ValueError("expected fixed external block")
    width, height = reference.length(s["width"]), reference.length(s["height"])
    if min(width, height) <= 0:
        raise ValueError("expected definite parent dimensions")
    return width, height, reference.frame(s, 0, 0, width, height, [0]*4)


def _unwrap(nodes, styles, start, flush):
    layer = []
    if styles[start].get("position") == "absolute":
        s = styles[start]
        if s.get("z-index") != "-1":
            raise ValueError("invalid external layer")
        backdrop.check_block(nodes[start], s, -1, {"z-index"})
        layer = reference.frame(s, 0, 0, reference.length(s["width"]), reference.length(s["height"]), [0]*4)
        start += 1
    if start+1 >= len(nodes):
        raise ValueError("missing enclosed Grid")
    parent = dict(styles[start])
    host = dict(styles[start+1])
    if host.get("display") not in GRID or host.keys() & {"float", "clear", "vertical-align", "writing-mode"}:
        raise ValueError("expected enclosed horizontal Grid")
    floating = parent.get("float") == "left"
    clip = parent.get("overflow-x") == parent.get("overflow-y") == "hidden"
    absolute = host.get("position") == "absolute"
    if sum((floating, clip, absolute)) > 1:
        raise ValueError("unsupported containing block")
    if floating:
        # No text or other inline boxes before the sole atomic inline.
        # Both a new BFC and an inline grid fit next to this left float.
        del parent["float"]
    elif clip:
        del parent["overflow-x"], parent["overflow-y"]
    elif absolute:
        if parent.pop("position", "") != "relative":
            raise ValueError("missing positioned parent")
    w, h, base = _block(nodes[start], parent)
    if (nodes[start+1]["parent"] != (-1 if floating else start) or
            any(not start+1 <= n["parent"] < i for i, n in enumerate(nodes[start+2:], start+2))):
        raise ValueError("expected a single enclosed Grid")
    layer.extend(base)
    if not float_diagrams.contained(layer):
        raise ValueError("clipped external layer")
    offset = {}
    bounds = None
    if floating:
        if (len(nodes) != start+2 or host.keys() - BLOCK - {"display"} or
                w+reference.length(host.get("width", "")) > (800 if flush else 784) or
                reference.length(host.get("height", "")) < 32):
            raise ValueError("uncertain Grid clearance or inline strut")
        offset["shift_x"] = w
    elif clip:
        # Overflow hidden establishes a formatting context: negative
        # margins shift the Grid inside it rather than collapsing through.
        if host["display"] != "grid" or "width" in host or "position" in host:
            raise ValueError("unsupported clipped Grid")
        offset.update(shift_x=reference.length(host.pop("margin-left", "0px")),
                      shift_y=reference.length(host.pop("margin-top", "0px")))
        if max(offset.values()) > 0:
            raise ValueError("expected clipped start overflow")
        host["width"] = f'{w-offset["shift_x"]}px'
        bounds = [w, h]
    elif absolute:
        if (host["display"] != "grid" or host.keys() - boxes.GRID - set(reference.SIDES)
                - {"position", "selected"} or any(host.get(d) != "0px" for d in reference.SIDES)):
            raise ValueError("expected stretch between four zero offsets")
        # root_box resolves auto dimensions from the definite padding
        # box and insets. Remove the *outer* positioning before painting.
        size = boxes.root_box(host, parent)
        host = {k: v for k, v in host.items() if k not in {"position", *reference.SIDES}}
        host.update({k: f"{size[k]}px" for k in SIZE})
    elif "position" in host:
        raise ValueError("unsupported positioned wrapper child")
    return start+1, parent, host, layer, offset, bounds


def _anonymous(nodes, styles):
    # A text-only subgrid generates a single unstyled anonymous child.
    # Its transparent glyphs still affect both intrinsic contributions.
    if styles[-1].get("display") != "grid" or not nodes[-1]["text"].strip(reference.SPACE):
        return nodes, styles
    s = styles[-1]
    if (not any(s.get("grid-template-"+axis) == "subgrid" for axis in ("columns", "rows")) or
            s.get("font-family") != "Ahem" or s.get("color") != "rgba(0, 0, 0, 0)" or
            nodes[-1].get("has_comment") or "white-space" in s):
        raise ValueError("unsupported anonymous Grid item")
    leaf = {k: v for k, v in s.items() if k in reference.TEXT and k != "display"}
    n = dict(nodes[-1], parent=len(nodes)-1, attrs={})
    return [*nodes[:-1], dict(nodes[-1], text=""), n], [*styles, leaf]


def pair(nodes, styles, start, ref, css, other, name, flush):
    if len(ref) != other+1:
        raise ValueError("expected one matching block")
    _, _, ink = _block(ref[other], css[other])
    if not ink or not float_diagrams.contained(ink):
        raise ValueError("missing or clipped independent reference")
    if start+1 < len(nodes) and nodes[start+1]["parent"] == -1 and not styles[start].keys() - BLOCK:
        if styles[-1].get("position") == "relative":
            return _relative(nodes, styles, start, name, ink)
        if any("native-first-line" in s for s in styles[start+2:]):
            return _lines(nodes, styles, start, name, ink, flush)
    i, parent, host, layers, offset, bounds = _unwrap(nodes, styles, start, flush)
    tree = [dict(nodes[i], parent=-1)] + [dict(n, parent=n["parent"]-i) for n in nodes[i+1:]]
    group = [host, *styles[i+1:]]
    if any("image" in n or s.keys() & {"z-index", "position", "float"} for n, s in zip(tree, group)):
        raise ValueError("unsupported wrapped stacking or image")
    result = diagram.request(*_anonymous(tree, group), 0, parent=parent)
    if any(b.get("paint_label") for b in protocol.flatten(result["children"])):
        raise ValueError("unexpected label in fixed wrapper")
    result.update(reference=name, backdrop=layers, expected_rectangles=ink)
    if bounds:
        result.update(property="grid-panel", clip=bounds, panel_offset=offset)
    elif host["display"] == "inline-grid":
        result.update(property="grid-panel", single_inline=True, panel_offset=offset)
    else:
        result["context"].update(offset)
        result.update(held_tile=0)
    return result
