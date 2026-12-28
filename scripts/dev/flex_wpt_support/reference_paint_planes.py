"""Paint the WPT control's floats, inline blocks and positioned descendants."""
from .position_style import PALETTE, edges, px

COLORS = PALETTE | dict(steelblue=0x4682b4, violet=0xee82ee, pink=0xffc0cb)


def metric(css):
    e = px(css.get("border", "0").split()[0])
    t, r, b, l = edges(css, "padding").values()
    width, height = px(css["width"]), px(css["height"])
    return (width+l+r+2*e, height+t+b+2*e, l+e, t+e)


def priority(s):
    relative = s.get("position") == "relative"
    if "z-index" in s and not relative:
        raise ValueError("invalid static control z-index")
    z = int(s.get("z-index", 0))
    return (0 if z < 0 else 1 if not relative else 2, z)


def control(root):
    s = root["style"]
    width, height, cursor, y = metric(s)
    planes, ink = [], []
    if "background" in s:
        ink.append([0, 0, width, height, COLORS[s["background"]]])
    for node in root["children"]:
        style = node["style"]
        if style.get("float") != "left" and style.get("display") != "inline-block":
            raise ValueError("not a floating or inline control")
        if "text" in node:
            raise ValueError("glyph stacking needs a text paint stream")
        t, r, b, l = edges(style, "margin").values()
        w, h, left, top = metric(style)
        group = [[cursor+l, y+t, w, h, COLORS[style["background"]]]]
        planes.append((priority(style), group))
        for kid in node["children"]:
            k = kid["style"]
            if kid["children"] or kid.get("text"):
                raise ValueError("not a solid grandchild")
            mt, mr, mb, ml = edges(k, "margin").values()
            cw, ch, _, _ = metric(k)
            rect = [cursor+l+left+ml, y+t+top+mt, cw, ch, COLORS[k["background"]]]
            if "z-index" in k:
                if "z-index" in style:
                    raise ValueError("nested stacking scope")
                planes.append((priority(k), [rect]))
            else:
                group.append(rect)
            top += mt + ch + mb
        cursor += l + w + r
        if cursor > width:
            raise ValueError("control requires wrapping")
    for _, group in sorted(planes, key=lambda entry: entry[0]):
        ink.extend(group)
    return ink
