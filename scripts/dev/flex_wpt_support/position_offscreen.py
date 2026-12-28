"""Verify offscreen margins and the contribution of absolute items to space distribution."""
import re
from .classic_ink_source import brush
from .geometry_text import text_fields
from .position_style import edges, px


def _label(node):
    if not node.get("text") or node["children"]:
        raise ValueError("expected a single positioned label")
    return text_fields(dict(text=node["text"], default_family="Times New Roman"), {})


def _strip(doc):
    root, = doc.roots
    style = root["style"]
    if (doc.body != {"margin": "0"} or doc.scripts or doc.caption or root.get("text")
            or style.keys() != {"background", "display", "justify-content"} or style["display"] != "flex"):
        raise ValueError("unsupported positioned label host")
    items, painted, hidden = [], [], []
    for node in root["children"]:
        css = dict(node["style"])
        child = dict(_label(node), **edges(css, "margin"))
        if css.get("position") == "absolute":
            child.update(absolute=True, top=px(css.pop("top")))
            css.pop("position")
            hidden.append(len(items) + 1)
        else:
            painted.append([node["text"], css.copy()])
        if css.keys() != {"background", "margin"}:
            raise ValueError("unsupported label formatting")
        items.append(child)
    box = dict(style="justify-content:" + style["justify-content"], available_width=800, children=items)
    return box, [style, painted], hidden


def atomic(test, reference):
    box, visible, hidden = _strip(test)
    control, other, detached = _strip(reference)
    if detached or len(hidden) != 1 or visible != other or not control["children"]:
        raise ValueError("different painted label strips")
    def paints(doc):
        root, = doc.roots
        return [brush(root), *(dict(brush(n), text=n["text"]) for n in root["children"])]
    return dict(boxes=[box, control], expected=visible, hidden=hidden, comparison="positioned-label-strip",
                position_items=paints(test), position_controls=paints(reference))


def inline(doc):
    node, = doc.roots
    css = dict(node["style"])
    value = css.pop("margin-top")
    if (doc.body or doc.scripts or doc.caption or
            css != {"background": "red", "position": "absolute", "display": "inline-flex"} or
            not re.fullmatch(r"-\d+em", value)):
        raise ValueError("unsupported positioned inline-flex")
    text = _label(node)
    margin = int(value[:-2]) * text["text_em"]
    item = dict(flex=True, style="display:inline-flex", absolute=True, margin_top=margin, children=[text])
    body = dict(block_host=True, flow_root=True, width=784, children=[item])
    blank = dict(fill=-1, edge=-1)
    return dict(boxes=[body], expected=[], comparison="empty-positioned-viewport", position_controls=[],
                position_items=[blank, brush(node), dict(blank, text=node["text"])])


def compare(case, results):
    if case["comparison"] == "positioned-label-strip":
        strip, control = results
        i, = case["hidden"]
        hidden = strip[i]
        visible = strip[:i] + strip[i + 1:]
        match = len(visible) > 1 and visible == control and all(min(v[2:]) > 0 for v in visible)
        ok = match and min(hidden[2:]) > 0 and hidden[1] + hidden[3] <= 0
    else:
        (_, box, label), = results
        ok = all(min(v[2:]) > 0 and v[1] + v[3] + 8 <= 0 for v in (box, label))
    return dict(status="passed" if ok else "failed", actual=results)
