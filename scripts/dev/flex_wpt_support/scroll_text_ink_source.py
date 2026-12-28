"""Retain layout and mutation queries alongside a live native paint capture."""
from copy import deepcopy
from . import relayout_requests
from .panel_colors import color
from .self_ink_source import _nodes, _word


def items(root):
    style = root["style"]
    brush = style.get("background", style.get("background-color"))
    if style.keys() & {"color", "border", "font", "font-size", "text-align"}:
        raise ValueError("unsupported scroll label paint")
    item = dict(fill=color(brush))
    if root.get("text"):
        item.update(text=root["text"])
    yield item
    for child in root["children"]:
        yield from items(child)


def requests(case, request):
    boxes = case["boxes"]
    lines = relayout_requests.requests(case, request) if "before" in case else list(map(request, boxes))
    probes = []
    for panel in case["surface"]["scroll_text"]:
        for index, paints in panel:
            trees = [case["before"][index]] if "before" in case else []
            tree = deepcopy(boxes[index])
            for node, paint in zip(_nodes(tree), paints, strict=True):
                if paint["fill"] >= 0:
                    node["image_background"] = paint["fill"]
                if "text" in paint and case["comparison"] in ("scroll-fixed-controls", "scroll-shrink-fixed"):
                    probes.append(_word(node, paint["text"], request).removesuffix(" spacing") + " atlas")
            body = " ".join(request(t).removeprefix("layout ") for t in trees + [tree])
            lines.append(f"panel scroll_text {len(trees)} {body}")
    return lines + probes
