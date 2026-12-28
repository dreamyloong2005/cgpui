"""Intrinsic sizing through a definite-width block containing a baseline Grid."""
from hashlib import sha256

from . import boxes, cascade
from .fixtures import Fixture, TAGS
from .layout_grid_model import label
from .measurements import Layout, metrics

NAME = "alignment/grid-align-baseline-nested-intrinsic-sizing-001.html"
DIGEST = "24ea2098edd52c52aa9d03f5a5422b0c909be509de5b0fb076d5c5486d7b08ac"


class InputDocument(Fixture):
    # Ordinary fixtures must not turn an unhandled form control into
    # an empty block or forward arbitrary attributes to the CSS cascade.
    tags = TAGS | {"input"}

    def handle_starttag(self, tag, attrs):
        if tag == "input" and any(k not in ("class", "data-expected-width") for k, _ in attrs):
            raise ValueError("expected a plain empty text input")
        super().handle_starttag(tag, attrs)


class Nested(Layout):
    def item(self, n, indices):
        node, style = self.nodes[n], self.styles[n]
        parent = node["parent"]
        if self.nodes[parent]["parent"] == -1:
            # Keep the actual block in the hierarchy: the outer grid has
            # to measure this item, not the grid's descendants directly.
            if (node["tag"] != "div" or node["text"].strip() or len(self.children[n]) != 1
                    or style.keys() != {"width"} or not boxes.px(style["width"]) > 0
                    or self.styles[parent] != {"display": "grid"}):
                raise ValueError("expected an undecorated definite-width wrapper")
            indices.append(n)
            return dict(boxes.dimensions(style), block_grid_host=True, children=self.items(n, indices))
        if self.styles[parent].keys() == {"width"}:
            if (style != {"display": "grid", "grid-template-columns": "auto",
                          "align-items": "baseline", "selected": True} or len(self.children[n]) != 1
                    or metrics(node).keys() != {"data-expected-width"}):
                raise ValueError("expected a single-track baseline-aligned grid")
            return super().item(n, indices)
        # Intrinsic heights and inline text advances vary with native
        # controls and fonts. Only the stretched border-box width is
        # observable, and both text variants are measured by CGPUI.
        if (self.children[n] or node["tag"] not in ("div", "input")
                or style.get("min-width") != "0px" or metrics(node).keys() != {"data-expected-width"}
                or style.keys() & {"justify-self", "width", "max-width", "position", "aspect-ratio"}):
            raise ValueError("expected a stretched baseline leaf")
        indices.append(n)
        box = boxes.dimensions(style)
        if node["tag"] == "input":
            if node["text"] or "height" in style:
                raise ValueError("expected a plain empty text input")
            box.update(text_input=True, text_em=boxes.px(style.get("font-size", "16px")))
        elif node["text"].strip():
            box.update(label(node["text"].strip(), style))
        return box


def cases(grid, browser):
    path = grid / NAME
    if sha256(path.read_bytes()).hexdigest() != DIGEST:
        raise ValueError("unreviewed nested baseline fixture")
    fixture = InputDocument(path, grid)
    (selector, nodes), = fixture.stages()
    data = dict(nodes=nodes, css="\n".join(fixture.css), selector=selector)
    styles, = cascade.computed_styles([data], browser)
    return list(Nested(nodes, styles).cases())
