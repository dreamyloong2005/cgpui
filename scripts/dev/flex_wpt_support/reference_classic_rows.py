"""Block margin collapse, reference floats, fixed anchors and duplicate labels."""
from .position_style import edges, px
from .reference_alignment_source import run


def plan(host, control, available, face, em):
    styles, probes = [], []
    outer = control["style"]
    if outer.keys() - {"display", "height", "width", "border", "background", "margin", "position",
                       "justify-content"} or outer.get("border") not in (None, "1px solid black"):
        raise ValueError("unexpected control panel")
    ids = []
    for child in control["children"]:
        s = dict(child["style"])
        if child["children"] or s.keys() - {"background", "display", "margin", "margin-bottom", "float",
                                            "width", "height", "position", "left", "top", "right", "content",
                                            "clear", "overflow", "text-align"}:
            raise ValueError("unsupported control flow")
        if child.get("text"):
            s["probe"] = len(probes)
            probes.append(dict(measure_text=True, **run(child, face, em)))
        ids.append((child.get("text"), s.get("background"), s.get("overflow")))
        styles.append(s)
    order, nested, unused = [], [], list(range(len(ids)))
    for child in host["children"]:
        s = child["style"]
        if s.get("visibility") == "collapse":
            order.append("collapsed")
            continue
        if s.get("position") == "absolute" and not child.get("text") and "height" not in s:
            order.append(dict(width=px(s["width"]), right=px(s["right"])))
            continue
        key = (child.get("text"), s.get("background"), s.get("overflow"))
        matches = [i for i in unused if ids[i] == key]
        if not matches or child["children"]:
            raise ValueError("no matching reference item")
        i = matches[-1] if host["style"].get("flex-direction") == "column-reverse" else matches[0]
        order.append(i)
        unused.remove(i)
        if s.get("display") == "flex":
            nested.append(i)
    if unused:
        raise ValueError("extra reference item")
    return dict(style=outer, available=available, items=styles, order=order, nested=nested), probes


def frames(plan, probes):
    s = plan["style"]
    edge = int("border" in s)
    width = px(s["width"]) if "width" in s else plan["available"] - 2 * edge
    boxes, cursor, top, bottom, row_height, height = [], 0, 0, 0, 0, 0
    for t in plan["items"]:
        tw, th = probes[t["probe"]] if "probe" in t else (0, 0)
        w, h = (px(t[k]) if k in t else n for k, n in (("width", tw), ("height", th)))
        mt, mr, mb, ml = edges(t, "margin").values()
        if t.get("position") == "absolute":
            x = px(t["left"]) + ml if "left" in t else width - px(t["right"]) - mr - w
            y = px(t["top"]) + mt
        elif t.get("display") == "block" and "float" not in t or t.get("clear") == "both":
            x = width - w - mr if t.get("float") == "right" else ml
            y = top + (max(bottom, mt) if "float" not in t else bottom + mt)
            top, bottom = y + h, mb
        elif t.get("float") == "left" or t.get("display") == "inline-block":
            if cursor + ml + w + mr > width:
                top, cursor, row_height = top + row_height, 0, 0
            x, y = cursor + ml, top + mt
            cursor += ml + w + mr
            row_height = max(row_height, mt + h + mb)
        elif s.get("display") == "flex" and s.get("justify-content") == "space-around":
            if len(probes) != 2:
                raise ValueError("unsupported label spacing")
            gap = (width - sum(q[0] for q in probes)) / 4
            if gap < 0:
                raise ValueError("reference requires shrinking")
            x, y = cursor + gap, 0
            cursor += w + gap * 2
        else:
            raise ValueError("unsupported control flow")
        height = max(height, y + h + mb)
        boxes.append([x + edge, y + edge, w, h])
    if "height" in s:
        height = px(s["height"])
    goal = [[0, 0, width + 2 * edge, height + 2 * edge]]
    for i in plan["order"]:
        if i == "collapsed":
            goal.append([None, None, 0, 0])
        elif isinstance(i, dict):
            goal.append([edge + width - i["right"] - i["width"], edge, i["width"], 0])
        else:
            goal.append(boxes[i])
            if i in plan["nested"]:
                x, y, _, h = boxes[i]
                goal.append([x, y, probes[plan["items"][i]["probe"]][0], h])
    return goal
