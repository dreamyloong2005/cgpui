"""Submit nested subjects plus unplaced, isolated word probes."""
from copy import deepcopy
from .panel_colors import color


def _walk(node):
    yield node
    for child in node.get("children", []):
        yield from _walk(child)


def requests(case, request):
    panels, probes = [], []
    for box, items in zip(case["boxes"], case["surface"]["nested"], strict=True):
        tree = deepcopy(box)
        fields = []
        for node, brush in zip(_walk(tree), items, strict=True):
            fill, edges = brush["paint"]
            fields.extend([color(fill), 0, 0, 0])
            if edges:
                stroke, = {c for _, _, c in edges.values()}
                node["border_ink"] = color(stroke)
            if "glyph" in brush:
                node["run_ink"] = color(brush["glyph"])
            for i, rgb in enumerate(brush.get("cells", [])):
                node[f"text_cell_{i}"] = color(rgb)
            if "text_em" in node:
                font = {k: v for k, v in node.items() if k.startswith("text_")}
                line = request(dict(font, measure_text=True)).removeprefix("layout -1 -1 ")
                probes.append("panel glyph " + line)
        body = request(tree).removeprefix("layout ")
        panels.append("panel nested " + body + " " + " ".join(map(str, fields)))
    return panels + probes
