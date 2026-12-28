"""Independent controls for fixed color strips and unscaled uniform image assets."""
from .flows_rgb import border, fill, outline
from . import flows_ahem
from .position_style import edges, px


def _image(host, width, height, y):
    image, = host["children"]
    if (image["tag"] != "img" or image["style"] != {"display": "block"} or
            host["style"].get("display") != "flex" or height is None):
        raise ValueError("expected sole, auto-sized image in fixed-height reference")
    resource = image["image"]
    w = height * resource["image_width"] / resource["image_height"]
    if w > width:
        raise ValueError("reference image requires shrinking")
    return [0, y, w, height, image["fill"]]


def _children(node, width, height, x, y):
    children = node["children"]
    mode = node["style"].get("display")
    if len(children) == 1 and children[0]["tag"] == "img":
        frame = _image(node, width, height, y)
        frame[0] += x
        yield frame
        return
    left = offset = previous = 0
    for child in children:
        t = child["style"]
        if (child["children"] or child.get("text") or child.get("image") or
                t.keys() - {"width", "height", "position", "top", "left", "margin", "padding",
                            "background", "background-color", "display", "background-clip", "flex"}):
            raise ValueError("unsupported reference descendant")
        w, h = px(t["width"]), px(t["height"])
        if t.get("position") == "absolute":
            left, offset = px(t["left"]), px(t["top"])
        elif mode == "flex" and t.get("flex") == "none":
            if left + w > width:
                raise ValueError("reference row overflows")
        elif "padding" in t and t.get("background-clip") == "content-box" and len(children) == 1:
            left = offset = px(t["padding"])
        elif t.get("display") == "inline-block" and len(children) == 1:
            if h != height or w > width:
                raise ValueError("unexpected reference inline geometry")
        elif "margin" in t and node["style"].get("position") == "absolute":
            mt, mr, mb, ml = edges(t, "margin").values()
            left, offset, previous = ml, offset + max(previous, mt), mb
        else:
            raise ValueError("unmodeled reference block flow")
        yield [x + left, y + offset, w, h, fill(t)]
        if mode == "flex":
            left += w
        elif "margin" in t:
            offset += h


def expected(target):
    ink, y = [], 0
    if target.ahem and len(target.roots) == 1 and target.roots[0].get("text"):
        return flows_ahem.expected(target.roots[0])
    for host in target.roots:
        s = host["style"]
        wrapper = None
        if s.keys() == {"height", "position"} and s["position"] == "relative":
            wrapper = px(s["height"])
            host, = host["children"]
            s = host["style"]
        if (host.get("text") or host.get("image") or
                s.keys() - {"width", "height", "background", "background-color", "border", "display",
                            "position", "top", "left"} or s.get("display") not in (None, "flex")):
            raise ValueError("unknown fixed reference root")
        edge, rgb = border(s)
        width = px(s["width"]) if "width" in s else target.available - 2 * edge
        height = px(s["height"]) if "height" in s else None
        x = px(s.get("left", "0"))
        top = y + px(s.get("top", "0"))
        if height is not None:
            frame = [x, top, width + edge * 2, height + edge * 2]
            if fill(s) is not None:
                ink.append([*frame, fill(s)])
            ink.extend(outline(frame, edge, rgb))
        elif edge or fill(s) is not None or len(target.roots) > 1:
            raise ValueError("unresolved reference height")
        ink.extend(_children(host, width, height, x + edge, top + edge))
        if s.get("position") != "absolute":
            y += wrapper if wrapper is not None else (height or 0) + edge * 2
    if not ink or any(r[4] is None for r in ink):
        raise ValueError("missing fixed reference paint")
    return ink
