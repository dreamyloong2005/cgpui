"""A vertical table's two style writes, separated by forced document reflows."""
from hashlib import sha256
import re

from . import boxes
from .fixtures import Fixture
from .harness_sources import declarations
from .parsing_cases import case

NAME = "grid-table-cell-001-crash.html"
DIGEST = "388c714878e1afda98feffc47ecbb211dbbf76161fb0f77f7be3c2d5b8f01d41"
FLUSH = r"document\.documentElement\.offsetHeight;\s*"
PROGRAM = re.compile(
    r"\s*function boom\(\)\s*\{\s*" + FLUSH +
    r'document\.getElementsByTagName\("table"\)\[0\]\.style\.inlineSize = "(\d+px)";\s*' + FLUSH +
    r'document\.getElementsByTagName\("td"\)\[0\]\.style\.display = "(inline-grid)";\s*' + FLUSH +
    r"\}\s*")


class _Table(Fixture):
    tags = {"table", "caption", "tbody", "tr", "td", "div"}


def request(grid):
    path = grid / NAME
    if sha256(path.read_bytes()).hexdigest() != DIGEST:
        raise ValueError("unreviewed table-cell crash program")
    doc = _Table(path, grid)
    if (doc.stack or doc.special or doc.loose_text or doc.css or len(doc.scripts) != 1 or
            doc.document_attrs.get("body") != {"onload": "boom();"} or
            [(e["tag"], e["parent"]) for e in doc.nodes] !=
            [("table", -1), ("caption", 0), ("tbody", 0), ("tr", 2), ("td", 3), ("div", -1)]):
        raise ValueError("missing table cell, floated caption or sibling")
    change = PROGRAM.fullmatch(doc.scripts[0])
    table, caption, group, row, cell, sibling = doc.nodes
    style, floating, *empty, tail = [declarations(e["attrs"].get("style", "")) for e in doc.nodes]
    if (not change or style != {"writing-mode": "vertical-rl", "table-layout": "fixed"}
            or floating != {"float": "inline-end"} or any(empty) or set(tail) != {"height"}
            or any(e["text"].strip() for e in (table, group, row, cell, sibling))
            or not re.fullmatch("[A-Z] [A-Z]", caption["text"])):
        raise ValueError("unsupported vertical table reflow")
    # HTML UA table border-spacing, td padding and body margin. The padding
    # stays on the td even after an anonymous cell wraps its new inline box.
    frame = dict(viewport_width=800, viewport_height=600, margin=8, spacing=2, cell_padding=1,
                 fixed_table=True, float_end=True, next_inline=boxes.px(change[1]))
    return case(cell["line"], "crash", "writing-mode:" + style["writing-mode"], "table-cell-crash", "no crash",
                context=frame, to="display:" + change[2], underlying=caption["text"],
                children=[boxes.dimensions(tail)],
                adaptation="vertical fixed table + inline-end float: flush, resize, flush, inline-grid td, flush")
