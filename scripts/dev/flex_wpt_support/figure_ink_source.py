"""Only the source tree, brushes and upright digit runs reach CGPUI."""
from copy import deepcopy
import re

from .position_style import PALETTE


def nodes(root):
    yield root
    for child in root.get("children", []):
        yield from nodes(child)


def requests(case, request):
    root, = deepcopy(case["boxes"])
    items = case["surface"]["figure"]
    for box, item in zip(nodes(root), items, strict=True):
        if item["fill"] is not None:
            box["image_background"] = item["fill"]
        if edge := item["edge"]:
            box["border_ink"] = edge[2]
        if ("image_width" in box) != ("resource" in item):
            raise ValueError("unmatched figure resource")
    fields = [int("labels" in case)]
    if "labels" in case:
        x, y, w, h, color = case["backdrop"]
        if x or y or len(case["labels"]) + 1 != len(items):
            raise ValueError("invalid figure underlay")
        fields.extend((w, h, color))
        for text, ink, mode in case["labels"]:
            if mode != "vertical-rl" or not re.fullmatch("[０-９]{3}\x00[０-９]{3}", text):
                raise ValueError("unsupported upright label")
            fields.append(PALETTE[ink])
            fields.extend("".join(str(int(d)) for d in line) for line in text.split("\0"))
    line = request(root).removeprefix("layout ")
    return ["panel figure " + line + " " + " ".join(map(str, fields))]
