"""Replay a named-track change on the same native subgrid and leaf."""
import re

from . import boxes, cascade, lanes_phases, reference, viewport
from .layout_phases import Stages, style
from .measurements import Layout, metrics
from .parsing_cases import case
from .parsing_literals import unquote

NAME = re.compile(r"grid-lanes/subgrid/grid-subgridded-to-grid-lanes/"
                  r"(column|row)-subgrid-placement-invalidation-001\.html")


def mutation(fixture, axis):
    nodes = fixture.nodes
    if (fixture.changes or any(fixture.document_attrs.values()) or fixture.loose_text or fixture.stack
            or len(fixture.scripts) != 1 or [n["parent"] for n in nodes] != [-1, 0, 1]
            or any(n["tag"] != "div" or n["text"].strip() for n in nodes)
            or [n["attrs"].get("id") for n in nodes] != ["grid-lanes", "subgrid", "item"]):
        raise ValueError("expected one named lane subgrid")
    s = Stages(fixture.scripts, nodes)
    offset = "offsetLeft" if axis == "column" else "offsetTop"
    s.expect(f'''"use strict";
              let grid_lanes = document.getElementById("grid-lanes");
              let item = document.getElementById("item");
              let item_offset = item.{offset};
              grid_lanes.style.gridTemplate{axis.title()}s =''')
    style(s.nodes[0], "grid-template-" + axis + "s", unquote(s.pop()))
    s.expect(f'; item_offset = item.{offset}; checkLayout("#item");')
    if s.pos != len(s.tokens):
        raise ValueError("unexpected trailing lane offset statements")
    return s.nodes


def probe(grid, name, browser, checks):
    axis = NAME.fullmatch(name)[1]
    cols = axis == "column"
    fixture = lanes_phases.Document(grid / name, grid)
    nodes = mutation(fixture, axis)
    data = [dict(css="\n".join(fixture.css), selector="#item", nodes=tree,
                 check_wrapper=True, lanes=True) for tree in (fixture.nodes, nodes)]
    before, after = cascade.computed_styles(data, browser)
    if not (viewport.origin(before) and viewport.origin(after)):
        raise ValueError("expected a flush body for offsetParent")
    root, child, leaf = after
    tracks = "grid-template-" + axis + "s"
    size = "width" if cols else "height"
    start, end = ("grid-" + axis + s for s in ("-start", "-end"))
    if (before[1:] != after[1:] or tracks not in before[0] or tracks not in root or
            before[0][tracks] == root[tracks] or {**before[0], tracks: root[tracks]} != root or
            root.keys() - {"display", "background-color", size, tracks} or
            root.get("display") != "grid-lanes" or size not in root or
            child != {"display": "grid", tracks: "subgrid", start: "1", end: "-1"}):
        raise ValueError("expected a changed lane template and a full-span subgrid")
    if (leaf.keys() - reference.BORDER - {size, start, end, "selected", "background-color"} or
            not leaf.get("selected") or not {size, start, end} <= leaf.keys() or
            metrics(nodes[0]) or metrics(nodes[1]) or
            metrics(nodes[2]).keys() != {"data-offset-x" if cols else "data-offset-y"}):
        raise ValueError("expected a single offset on a fixed-size subgrid item")
    boxes.px(leaf[size])
    boxes.px(root[size])
    context = boxes.root_box(root, {"width": "800px"})
    context.update(grid_profile=1, lane_rows=not cols, lane_feedback=1)
    children = Layout(nodes, after).items(0, [0])
    return case(nodes[2]["line"], "geometry", boxes.template(before[0]), tracks,
                to=boxes.template(root), children=children, context=context,
                checks=list(checks(nodes[2], 2, context)), layout_selector="#item",
                layout_replay="inert-snapshot")
