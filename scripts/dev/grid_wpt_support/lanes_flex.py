"""Column flex items with one auto lane and a definite flex basis."""
import re

from . import boxes, viewport
from .measurements import metrics
from .parsing_cases import case

NAME = "grid-lanes/grid-lanes-container-minimum-size-single-axis-scroll-container.html"
ITEM = {"display", "width", "aspect-ratio", "flex-basis", "overflow-x", "overflow-y", "selected"}


def stages(document):
    if (document.changes or any(document.document_attrs.values()) or len(document.scripts) != 1 or
            not re.fullmatch(r"\s*checkLayout\('\.masonry'\);\s*", document.scripts[0])):
        raise ValueError("expected a single column-flex checkLayout")
    return document.stages()


def probes(nodes, styles, checks):
    viewport.origin(styles)
    if (len(nodes) != len(styles) or len(nodes) < 4 or len(nodes) % 2 or
            nodes[0]["tag"] != "p" or styles[0].keys() - {"margin-top", "margin-bottom"} or
            metrics(nodes[0]) or metrics(nodes[1]) or any(n["parent"] != -1 for n in nodes[:2]) or
            any(n["tag"] != "div" or n["text"].strip() for n in nodes[1:]) or
            styles[1] != {"display": "flex", "flex-direction": "column"}):
        raise ValueError("expected a caption and an unconstrained column flex container")
    for i in range(2, len(nodes), 2):
        root, content = styles[i:i+2]
        cols = "grid-template-columns" in root
        axis = "grid-template-columns" if cols else "grid-template-rows"
        if (nodes[i]["parent"] != 1 or nodes[i+1]["parent"] != i or
                root.keys() != ITEM | {axis} or root["display"] != "grid-lanes" or
                not root["selected"] or root[axis] != "auto" or
                any(root[k] not in {"clip", "hidden"} for k in ("overflow-x", "overflow-y")) or
                content.keys() != {"width", "height"} or metrics(nodes[i+1]) or
                metrics(nodes[i]).keys() != {"data-expected-width", "data-expected-height"}):
            raise ValueError("unsupported grid-lanes flex item")
        child = boxes.dimensions(content)
        if not {"width", "height"} <= child.keys():
            raise ValueError("expected fixed flex item content")
        context = dict(width=boxes.px(root["width"]), flex_basis=boxes.px(root["flex-basis"]),
                       declarations=boxes.declarations(root, {"aspect-ratio"}),
                       scrollable_x=root["overflow-x"] == "hidden", scrollable_y=root["overflow-y"] == "hidden",
                       grid_profile=1, lane_rows=not cols, lane_flex=1)
        yield case(nodes[i]["line"], "geometry", boxes.template(root), context=context,
                   checks=list(checks(nodes[i], 0, context)), children=[child])
