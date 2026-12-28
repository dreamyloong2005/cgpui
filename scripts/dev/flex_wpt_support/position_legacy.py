"""Inert legacy box references: translate after layout, compare text in writing order."""
from .geometry_text import text_fields
from .position_content import read
from .position_panels import _underlay, native
from .position_style import px


def overlap(test):
    underlay, panel = test.roots
    css = dict(panel["style"])
    horizontal, vertical = css.pop("translate").split()
    align = css.pop("-webkit-box-align")
    if css["display"] != "-webkit-box" or css.keys() != {"display", "width", "height"}:
        raise ValueError("unexpected legacy overlap host")
    box, layer = native(dict(panel, style=css))
    box["style"] = "display:-webkit-box;-webkit-box-align:" + align
    layer.update(x=px(horizontal), y=px(vertical), below=0)
    return dict(boxes=[box], layers=[layer], backdrop=[_underlay(underlay)])


def _vertical(doc, display):
    node, = doc.roots
    if doc.caption or doc.scripts or doc.body or node["children"]:
        raise ValueError("expected a single unstyled label in the panel")
    css = node["style"]
    if css != {"display": display, "writing-mode": "vertical-rl"}:
        raise ValueError("unexpected legacy writing mode reference")
    text = node["text"]
    run = text_fields(dict(text=text, default_family="Times New Roman"), {"writing-mode": css["writing-mode"]})
    box = dict(style="display:" + display + ";writing-mode:" + css["writing-mode"],
               available_width=784, children=[dict(run, style="writing-mode:" + css["writing-mode"])])
    return text, box


def vertical(path, url, target, ref):
    source = read(path, url)
    control = read(target, ref)
    if source.refs != [[ref, "=="]] or control.refs:
        raise ValueError("mismatched vertical reference")
    text, test = _vertical(source, "-webkit-box")
    label, other = _vertical(control, "flex")
    if text != label or not text:
        raise ValueError("different vertical labels")
    empty = dict(fill=-1, edge=-1)
    return dict(boxes=[test, other], expected=label, comparison="legacy-vertical-label",
                position_items=[empty, dict(empty, text=text)],
                position_controls=[dict(empty), dict(empty, text=label)])


def compare(results):
    actual, control = results
    _, (_, _, width, height) = actual
    ok = actual == control and height > width > 0
    return dict(status="passed" if ok else "failed", actual=results)
