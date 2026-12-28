"""Narrow rowspan grammar: horizontal, undecorated, middle-aligned cells."""
import re

from . import flow_table_boxes, flow_table_source
from .geometry_dimensions import EDGES
from .square_source import Source


class SpanningSource(Source):
    def handle_starttag(self, tag, attrs):
        if tag != "td" or "rowspan" not in dict(attrs):
            return super().handle_starttag(tag, attrs)
        (value,) = [v for k, v in attrs if k == "rowspan"]
        if not re.fullmatch(r"[1-9]\d{0,2}", value or "") or int(value) > 256:
            raise ValueError("invalid rowspan")
        super().handle_starttag(tag, [(k, v) for k, v in attrs if k != "rowspan"])
        self.nodes[-1]["attrs"]["rowspan"] = value


def document(path, links):
    title, (source,) = flow_table_source.document(path, links, reader=SpanningSource)
    if title or source["start"] or not source["nodes"] or not source["nodes"][0].get("zero_spacing"):
        raise ValueError("expected an isolated zero-spacing table")
    return source


_STYLES = {"table": {"wrapper", "box-sizing", "width", "overflow-x", "overflow-y"},
           "tr": {"vertical-align"},
           "td": {"vertical-align", "background-color", "overflow-x", "overflow-y", "width"},
           "div": {"background-color", "width", "height", "flex-wrap"},
           "p": {"color", "width"} | {"margin-" + side for side in EDGES}
                | {"border-" + side + "-color" for side in EDGES}}
_TAGS = {"table": (None, "table"), "tr": ("table", "table-row"), "td": ("tr", "table-cell"),
         "div": ("td", "flex"), "p": ("div", "block")}


def panel(source, styles, *, control):
    nodes = source["nodes"]
    for i, (node, css) in enumerate(zip(nodes, styles, strict=True)):
        tag, parent = node["tag"], node["parent"]
        owner, display = _TAGS[tag]
        if control and tag == "div":
            display = "block"
        if (parent < 0 and i or (nodes[parent]["tag"] if parent >= 0 else None) != owner or
                css.get("display", "block") != display or css.keys() - _STYLES[tag] - {"display", "selected"}):
            raise ValueError("unsupported spanning table structure or styles")
        if tag in {"tr", "td"} and css.get("vertical-align") != "middle":
            raise ValueError("non-middle alignment")
        if tag == "p":
            text = node["text"].strip(" \n\r\t\f")
            if control or text != "\xa0" and not re.fullmatch(r"[A-Za-z]+", text):
                raise ValueError("unsupported cell label")
        elif node["text"].strip(" \n\r\t\f"):
            raise ValueError("unexpected mixed cell contents")
        if tag == "td" and (len(node.get("offsets", [])) != 1 or
                not control and not css.get("overflow-x") == css.get("overflow-y") == "hidden"):
            raise ValueError("unclipped or non-singleton cell")
    if styles[0].get("wrapper") != [{}, {}]:
        raise ValueError("styled table wrapper")
    (box,), (layer,) = flow_table_boxes.build(source, styles)
    table, = box["children"]
    if not 0 < table["width"] <= box["width"] or table["table_spacing"]:
        raise ValueError("unsupported table dimensions")
    cells = (cell for row in table["children"] for cell in row["children"])
    for cell, n in zip(cells, (n for n in nodes if n["tag"] == "td"), strict=True):
        cell["rowspan"] = int(n["attrs"].get("rowspan", 1))
        block, = cell["children"]
        if block["height"] <= 0 or control and "width" in block:
            raise ValueError("expected definite block height and auto-width control")
        if not control and (not block.get("children") or block["width"] <= 0):
            raise ValueError("missing definite-width flex with items")
    return box, layer["ink"]
