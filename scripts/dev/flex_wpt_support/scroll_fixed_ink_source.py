"""Observed box trees for the solid scroll fixtures, including asymmetric borders."""
from copy import deepcopy

from .flows_ink_source import _nodes
from .panel_colors import color
from .position_style import SIDES, edges


def brush(node):
    style = node["style"]
    fields = style.get("border", "0 solid black").split()
    fields.remove("solid")
    stroke = color(fields.pop())
    widths = edges({"border": style.get("border-width", fields[0] if fields else "0")}, "border")
    fill = style.get("background-color", style.get("background"))
    clip = style.get("overflow", "visible")
    if node.get("text") or clip not in ("visible", "hidden", "scroll", "auto"):
        raise ValueError("unsupported solid scroll item")
    position = {None: 0, "relative": 2, "absolute": 1}[style.get("position")]
    return dict(fill=color(fill) if fill else None, placement=position,
                edges={s: [widths["border_" + s], stroke] for s in SIDES if widths["border_" + s]},
                clip=clip != "visible", forced=clip == "scroll")


def items(root):
    yield brush(root)
    for child in root["children"]:
        yield from items(child)


def styled(box, brushes):
    tree = deepcopy(box)
    if len(brushes) > 1 and brushes[1].get("inset"):
        tree["children"].insert(0, dict(absolute=True, left=0, top=0, right=0, bottom=0))
    for node, paint in zip(_nodes(tree), brushes, strict=True):
        if paint["edges"]:
            node["border_ink"], = {v for _, v in paint["edges"].values()}
        if bool(node.get("clip_overflow")) != paint["clip"]:
            raise ValueError("different authored overflow and clip flags")
    return tree


def scenes(case):
    prior = case.get("before", [None] * len(case["boxes"]))
    for box, brushes, initial in zip(case["boxes"], case["surface"]["scroll_fixed"], prior, strict=True):
        yield ([initial] if initial is not None else []) + [styled(box, brushes)], brushes


def requests(case, request):
    lines = []
    for trees, brushes in scenes(case):
        fields = [f"{b['fill'] if b['fill'] is not None else -1} {b.get('level', 0)} "
                  f"{b.get('placement', 0)} {int(b['clip'])}" for b in brushes]
        body = " ".join(request(tree).removeprefix("layout ") for tree in trees)
        mutation = f"relayout {len(trees)-1} " if len(trees) > 1 else ""
        lines.append("paint observed " + mutation + body + " " + " ".join(fields))
    return lines
