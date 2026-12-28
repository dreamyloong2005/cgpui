"""Collect the two documents' own colors, border, anonymous runs and input values."""
from .figure_ink_source import nodes
from .panel_colors import color
from .position_style import px


def _item(node):
    s = node["style"]
    bg = s.get("background", s.get("background-color"))
    fill = 0xffffe0 if bg == "lightyellow" else color(bg) if bg else None
    item = dict(fill=fill, text=node.get("text", ""), ink=0)
    if node["tag"] == "input":
        item.update(widget=node["attrs"]["type"], text=node["attrs"].get("value", ""))
        if item["widget"] == "text":
            item["fill"] = 0xf8f8f8
    if "border" in s:
        if s["border"] != "1px solid black":
            raise ValueError("unsupported baseline border")
        item["border"] = 0
    return item


def panel(row, inline=False):
    if inline:
        child, = row["children"]
        host = _item(child)
        return dict(items=[dict(host, text=""), dict(host, fill=None)], margin=px(child["style"]["margin-top"]))
    return dict(items=[_item(n) for n in nodes(row)])


def pair(test, target, inline=False):
    return dict(surface=dict(line_runs=[panel(test, inline)]), line_runs_controls=[panel(target, inline)])


def tables(colors, plans):
    subjects, targets, blanks = [], [], []
    for brushes, plan in zip(colors, plans, strict=True):
        subjects.append(dict(items=[dict(fill=fill, text=text, ink=0) for fill, text in brushes]))
        labels = [label for row in plan["rows"] for cell in row for label in cell["labels"]]
        blanks.extend(label["probe"] for label in labels if label["blank"])
        targets.append(dict(items=[dict(text=label["text"], ink=0, probe=label["probe"])
                                   for label in labels if not label["blank"]]))
    return dict(surface=dict(line_runs=subjects), line_runs_controls=targets, line_runs_struts=blanks)
