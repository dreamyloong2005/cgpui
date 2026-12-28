"""Expand the alignment matrix's two inert template-cloning loops."""
import json
import re

from .reftest_edges import Document
from .reftest_header import stylesheet

PATH = re.compile(r"subgrid/alignment-in-subgridded-axes-\d+(?:-ref)?\.html")
LANE = re.compile(r"grid-lanes/subgrid/grid-subgridded-to-grid-lanes/alignment/"
                  r"(?:column|row)-subgrid-alignment-in-subgridded-axis-002(?:-ref)?\.html")
_ARRAY = r'(\["[a-z]+(?:", "[a-z]+)*"\])'
_HEADER = re.compile(
    r'"use strict"; let align_properties = ' + _ARRAY + r'; let justify_properties = ' + _ARRAY +
    r'; let wrapper = document\.getElementById\("wrapper"\); '
    r'wrapper\.style\.gridTemplateColumns = \x60repeat\(\$\{justify_properties\.length \* 2\}, ([1-9]\d{0,2}px)\)\x60; '
    r'for \(let align_self of align_properties\) \{ ')
_INNER = ('for (let justify_self of justify_properties) { '
          'let grid = document.getElementById("grid").content.cloneNode(true); '
          'grid.querySelector(".item").classList.add(align_self, justify_self); ')
_ORTHOGONAL = 'grid.querySelector(".subgrid").classList.add("vlr"); '
_APPEND = 'wrapper.appendChild(grid); } '


class Matrix(Document):
    tags = Document.tags | {"template"}


def _program(script, lanes=False):
    script = " ".join(re.sub(r"(?m)^[ \t]*//[^\r\n]*", "", script).split())
    header = _HEADER.match(script)
    body = _INNER+_APPEND+_INNER+_ORTHOGONAL+_APPEND+"}"
    if lanes:
        body = re.sub(r'\bgrid\b', 'lanes', body).replace('"lanes"', '"grid-lanes"')
    if not header or script[header.end():] != body:
        raise ValueError("unsupported template clone program")
    align, justify = map(json.loads, header.groups()[:2])
    if len(align)*len(justify) > 64:
        raise ValueError("oversized alignment matrix")
    return align, justify, header[3]


def source(path, grid):
    doc = Matrix(path, grid)
    lanes = bool(LANE.fullmatch(path.relative_to(grid).as_posix()))
    host = "grid-lanes" if lanes else "grid"
    if (doc.stack or doc.special or doc.loose_text or len(doc.scripts) != 1 or
            any(doc.document_attrs.values()) or any(n["text"].strip() for n in doc.nodes) or
            [(n["tag"], n["attrs"], n["parent"]) for n in doc.nodes] != [
                ("div", {"id": "wrapper"}, -1), ("template", {"id": host}, -1),
                ("div", {"class": host}, 1), ("div", {"class": "subgrid"}, 2),
                ("div", {"class": "item"}, 3)]):
        raise ValueError("unexpected alignment template")
    align, justify, length = _program(doc.scripts[0], lanes)
    style = f"grid-template-columns: repeat({2*len(justify)}, {length})"
    nodes = [dict(doc.nodes[0], attrs={"id": "wrapper", "style": style})]
    root, subgrid, item = doc.nodes[2:]
    for block in align:
        for orthogonal in (False, True):
            for inline in justify:
                i = len(nodes)
                classes = "subgrid vlr" if orthogonal else "subgrid"
                nodes.extend([dict(root, parent=0),
                              dict(subgrid, parent=i, attrs={"class": classes}),
                              dict(item, parent=i+1, attrs={"class": f"item {block} {inline}"})])
    return dict(nodes=nodes, css=stylesheet(doc.css), selector="*", check_wrapper=True, images={})
