"""Read each document independently. Retain author chrome and the original widget identities."""
from .figure_ink_source import nodes
from .flow_forms_boxes import box
from .position_style import PALETTE, px


def _brush(node):
    style = node["style"]
    brush = dict(fill=PALETTE[style.get("background", style.get("background-color", "transparent"))])
    if style.get("visibility") == "hidden":
        if node["attrs"].get("type") != "checkbox" or node["children"] or brush["fill"] is not None:
            raise ValueError("unexpected hidden form content")
        brush["hidden"] = True
    border = style.get("border")
    if border not in (None, "none"):
        width, rule, color = ("3px solid black" if border == "solid" else border).split()
        if rule not in ("solid", "dotted") or px(width) <= 0:
            raise ValueError("unsupported form stroke")
        brush.update(border=[px(width), PALETTE[color]], rule=rule)
    return brush


def _panel(roots):
    items, widgets, labels = [], [], []
    for root in roots:
        for node in nodes(root):
            tag = node["tag"]
            if tag != "option":
                items.append(_brush(node))
            widget = node["attrs"].get("type", "text") if tag == "input" else tag
            if tag not in ("div", "option"):
                widgets.append(widget)
            if node.get("text"):
                labels.append(node["text"])
    return dict(items=items, widgets=widgets, labels=labels)


def _line(root):
    field, = root["children"]
    label, = field["children"]
    return dict(items=[_brush(root), dict(fill=None), _brush(field)], widgets=["fieldset", "legend"],
                labels=[root["content"], label["text"], field["content"]])


def describe(case, test, target):
    kind = case["comparison"]
    if kind == "form-toggles":
        source = [_panel([root]) for root in test.roots]
        controls = [dict(_panel([root]), block=box(root, root=True)) for root in target.roots]
    elif kind == "form-fieldset-line":
        source, controls = [_line(test.roots[0])], [_line(target.roots[0])]
    else:
        source, controls = [_panel(test.roots)], [_panel(target.roots)]
        if kind == "form-overflow":
            if controls[0]["widgets"] or target.roots[0]["children"][0]["tag"] != "div":
                raise ValueError("not a block scroll reference")
            controls[0]["widgets"].append("scroll-box")
    case.update(surface=dict(forms=source), forms_controls=controls)
