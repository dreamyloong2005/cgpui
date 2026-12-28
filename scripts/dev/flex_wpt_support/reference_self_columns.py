"""Resolve clear floats, block stretch, and centering wrappers in column controls."""
from .position_style import px
from .reference_alignment_source import EDGES, FONT, extent, geometry


def flatten(outer):
    for child in outer["children"]:
        css = child["style"]
        if child["tag"] == "span" and child.get("text") == "hacky text" and css.get("visibility") == "hidden":
            # Final clearing line reproduces the last float's height.
            if child is not outer["children"][-1]:
                raise ValueError("unexpected clearing line")
        elif not child.get("text") and not child["children"] and css.get("clear") == "both":
            continue
        elif child["children"]:
            if css.get("text-align") == "center":
                label, = child["children"]
                if label["style"].get("display") != "inline-block":
                    raise ValueError("unknown centered wrapper")
                yield label, "center", css
            elif css.get("float") == "right" and all(n["style"].get("float") == "left" for n in child["children"]):
                for label in child["children"]:
                    yield label, "group", css
            else:
                raise ValueError("unknown column wrapper")
        else:
            yield child, css.get("float", "center" if css.get("margin") == "auto" else "block"), {}


def frames(plan, probes):
    host = plan["host"]
    width, rtl = px(host["width"]), host.get("direction") == "rtl"
    root = geometry(host, False)
    inner = extent(root, "left")
    items, group_width = [], 0
    for row in plan["rows"]:
        css, mode, wrapper = row
        if css.keys() - EDGES - FONT - {"clear", "direction", "background", "text-align", "float", "display"}:
            raise ValueError("unknown column control style")
        box = geometry({k: v for k, v in css.items() if k in EDGES})
        _, natural, height = next(probes)
        left, right = (0 if box[k] == "auto" else box[k] for k in ("margin_left", "margin_right"))
        edges = extent(box, "left") + extent(box, "right")
        if "width_percent" in box and box["width_percent"] != 100:
            raise ValueError("unexpected percentage")
        stretch = max(0, width - left - right - edges) if mode == "block" else natural
        w = box.get("width", width if "width_percent" in box else stretch) + edges
        total = w + left + right
        if mode == "group":
            group_width = max(group_width, total)
        items.append((mode, wrapper, box, w, total, left, height + extent(box, "top") + extent(box, "bottom")))
    y, bottom, previous, result = extent(root, "top"), 0, None, []
    for mode, wrapper, box, w, total, left, h in items:
        if mode == "center":
            cell = px(wrapper["width"]) if "width" in wrapper else width
            inset = px(wrapper.get("margin-right" if rtl else "margin-left", "0"))
            shift = (width - cell - inset if rtl else inset) + (cell - total) / 2
        elif mode == "group":
            shift = width - group_width
        elif mode in ("left", "right", "block"):
            shift = width - total if mode == "right" or (mode == "block" and rtl) else 0
        else:
            raise ValueError("unknown column reference placement")
        top = box["margin_top"]
        top = 0 if top == "auto" else top
        y += max(bottom, top) if previous == mode == "block" else bottom + top
        result.append([inner + shift + left, y, w, h])
        y += h
        bottom = 0 if box["margin_bottom"] == "auto" else box["margin_bottom"]
        previous = mode
    return [[0, 0, width + inner + extent(root, "right"), y + bottom + extent(root, "bottom")], *result]
