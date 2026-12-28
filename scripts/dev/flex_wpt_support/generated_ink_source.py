"""Authored brushes and glyph requests. Never trim significant preformatted blanks."""
from copy import deepcopy

from . import figure_ink_source
from .panel_colors import color
from .position_style import px
from .self_ink_source import _nodes, _word


def brush(node):
    css = node["style"]
    item = dict(fill=color(css["background"]) if "background" in css else None,
                edge=None, ink=0, order=int(css.get("order", 0)))
    if border := css.get("border"):
        width, pattern, name = border.split()
        if width != "1px" or pattern not in ("solid", "dashed", "dotted"):
            raise ValueError("unsupported run border")
        item["edge"] = [1, pattern, color(name)]
    if "image" in node:
        item["resource"] = node["fill"]
    if node.get("text") and css.get("visibility") != "collapse" and css.get("color") != "transparent":
        item["text"] = node["text"].removesuffix("\0")
        item["top"] = px(css.get("padding-top", "0"))
        item["split"] = node["tag"] != "anonymous" and len(item["text"].split()) > 1
    return item


def describe(doc):
    return [[brush(n) for n in [host, *host["children"]]] for host in doc.roots]


def requests(case, request):
    panels = case["surface"]["generated"]
    lines, probes = [], []
    for tree, items in zip(case["boxes"][:len(panels)], panels, strict=True):
        if any("resource" in i for i in items):
            if any("text" in i for i in items):
                raise ValueError("combined image and text panel")
            figure = dict(boxes=[tree], surface=dict(figure=items))
            lines.extend(figure_ink_source.requests(figure, request))
            continue
        root = deepcopy(tree)
        for node, item in zip(_nodes(root), items, strict=True):
            node["run_ink"] = item["ink"]
            if item["fill"] is not None:
                node["image_background"] = item["fill"]
            if item["edge"]:
                node["border_ink"] = item["edge"][2]
            if item.get("text") and not item.get("solid"):
                text = item["text"]
                line = _word(node, text, request)
                probes.append(line.removesuffix("spacing") + "phrase" if len(text.split()) > 1 else line)
        lines.append("panel generated " + request(root).removeprefix("layout "))
    return lines + list(map(request, case["boxes"][len(panels):])) + probes
