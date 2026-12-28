"""Serialize source-side decorations beside the original replaced tree."""
from copy import deepcopy
from .figure_ink_source import nodes


def requests(case, request):
    if case["comparison"] == "replaced-icon-viewports":
        from . import symbol_ink_source
        return symbol_ink_source.requests(case, request)
    lines = []
    for root, panel in zip(case["boxes"], case["surface"]["replaced"], strict=True):
        tree = deepcopy(root)
        if case["comparison"] == "snapped-item-edges":
            _, item, child = panel["items"]
            tree["children"][0]["border_ink"] = item["edge"][2]
            fields = [-1, 0, 0, 0, -1, 0, 0, int(panel["clip"]), child["fill"], 0, 0, 0]
            lines.append("paint observed " + request(tree).removeprefix("layout ") + " " + " ".join(map(str, fields)))
            continue
        for box, item in zip(nodes(tree), panel["items"], strict=True):
            if item["fill"] is not None:
                box["image_background"] = item["fill"]
            if edge := item["edge"]:
                box["border_ink"] = edge[2]
            if ("image_width" in box) != ("resource" in item):
                raise ValueError("inconsistent replaced source")
        under = panel.get("under")
        prefix = "0"
        if under:
            if under[:2] != [0, 0]:
                raise ValueError("offset replaced backdrop")
            prefix = "1 " + " ".join(map(str, under[2:]))
        lines.append("panel replaced " + prefix + " " + request(tree).removeprefix("layout "))
    return lines
