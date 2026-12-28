"""Encode the Flex page's borders, live trees and unpositioned digit probes."""
from copy import deepcopy

from .panel_colors import color
from .position_style import px
from .self_ink_source import _word


def _border(css):
    width, kind, name = css["border"].split()
    if kind != "solid" or px(width) <= 0:
        raise ValueError("unsupported matrix stroke")
    return [px(width), color(name)]


def describe(panel):
    items = []
    for leaf in panel["children"]:
        label, = leaf["children"]
        css = label["style"]
        if css["text-align"] != "center" or leaf["style"]["justify-content"] != "center":
            raise ValueError("uncentred matrix label")
        items.append(dict(text=label["text"], vertical=css["writing-mode"] != "horizontal-tb",
                          border=_border(leaf["style"])))
    return dict(border=_border(panel["style"]), items=items)


def requests(case, request):
    lines, probes = [], []
    for box, panel in zip(case["boxes"], case["surface"]["scroll_matrix"], strict=True):
        tree = deepcopy(box)
        tree["border_ink"] = panel["border"][1]
        for node, item in zip(tree["children"], panel["items"], strict=True):
            node["border_ink"] = item["border"][1]
            label, = node["children"]
            probes.append(_word(label, item["text"], request))
        lines.append("panel scroll_matrix " + request(tree).removeprefix("layout "))
    return lines + probes
