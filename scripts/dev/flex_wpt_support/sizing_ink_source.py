"""Preserve unpositioned measurement requests; send only authored colors and radii."""
from copy import deepcopy

from .self_ink_source import _nodes, _word


def requests(case, request):
    panels = case["surface"]["sizing"]
    trees = deepcopy(case["boxes"][:len(panels)])
    queries, masks = [], []
    for tree, items in zip(trees, panels, strict=True):
        radii = []
        for node, item in zip(_nodes(tree), items, strict=True):
            if item["fill"] >= 0:
                node["image_background"] = item["fill"]
            if item["edge"] >= 0:
                node["border_ink"] = item["edge"]
            radii.append(str(item["radius"]))
            if item.get("ahem"):
                node["glyph_r"] = 0
            else:
                masks.extend(_word(node, word, request) for word in item.get("text", "").split())
        queries.append("panel sizing " + request(tree).removeprefix("layout ") + " " + " ".join(radii))
    measures = case["boxes"][len(panels):]
    if any(not item.get("measure_text") for item in measures):
        raise ValueError("invalid sizing probe")
    return queries + list(map(request, measures)) + masks
