"""Send unmodified CSS geometry with the source's background, stroke and foreground."""
from copy import deepcopy

from .figure_ink_source import nodes


def requests(case, request):
    lines = []
    for panel, tree in zip(case["surface"]["basis"], deepcopy(case["boxes"]), strict=True):
        for item, box in zip(panel["items"], nodes(tree), strict=True):
            if item["fill"] is not None:
                box["image_background"] = item["fill"]
            if item["edge"]:
                box["border_ink"] = item["stroke"]
            if ("resource" in item) != ("image_width" in box) or ("text" in item) != ("word_0" in box):
                raise ValueError("unmatched intrinsic item")
            if "text" in item:
                box["run_ink"] = item["ink"]
        lines.append("panel basis " + request(tree).removeprefix("layout "))
    return lines
