"""External contexts for static and dynamic checkLayout observations."""
import re

from . import boxes, layout_relations
from .layout_intrinsic_hosts import intrinsic_hosts
from .layout_position_hosts import PositionedLayout
from .measurements import Layout, metrics
from .parsing_cases import case, unsupported

ZERO = {"margin-" + side: "0px" for side in ("top", "bottom", "left", "right")}


def viewport(fixture, stages):
    if not any(nodes and nodes[0].get("viewport_body") for _, nodes in stages):
        return False
    if (fixture.loose_text or fixture.stack or fixture.document_attrs.get("html") or
            set(fixture.document_attrs.get("body", {})) - {"onload"}):
        raise ValueError("unsupported document context for viewport offsets")
    return True


class _Viewport(Layout):
    def external_context(self, n, box):
        if (self.nodes[n]["parent"] != 1 or not {"width", "height"} <= box.keys() or
                any(side in self.styles[n] for side in ("left", "top", "right", "bottom"))):
            raise ValueError("viewport position requires a fixed static-position box")
        box.update(cb_x=0, cb_y=0, cb_width=800, cb_height=600)


def _viewport(nodes, styles):
    # A normal-flow block at the origin of a marginless body uses the
    # 800 x 600 test viewport as the offset reference. Don't infer the
    # body's size from expectations or ask for used style values.
    wrapper = styles[0].get("wrapper")
    if wrapper not in ([{}, ZERO], [{}, {**ZERO, "width": "800px"}]):
        raise ValueError("expected a zero-origin full-viewport body")
    first = {k: v for k, v in styles[0].items() if k != "wrapper"}
    if "position" in first or "float" in first or "writing-mode" in first:
        raise ValueError("unsupported viewport flow")
    host = dict(tag="div", line=1, text="", parent=-1, attrs={})
    tree = [host, *(dict(node, parent=node["parent"] + 1) for node in nodes)]
    # The offset adapter requires the first child of a simple positioned
    # wrapper. The synthetic host is not a layout box on the native wire.
    return _Viewport(tree, [{"position": "relative", "width": "800px"}, first, *styles[1:]])


def _max_content(nodes, styles):
    # A max-content block with no edges and a single normal auto-width
    # child grid has exactly that child's max-content width. Keep its
    # definite height as the basis for the grid's percentages. Only the
    # native Grid may count auto-repeat rows and measure that width.
    tree, computed = nodes.copy(), styles.copy()
    for i, (node, style) in enumerate(zip(nodes, styles, strict=True)):
        if not node.get("style_changes") or style.get("width") != "max-content" or "display" in style:
            continue
        if (node["parent"] >= 0 or node["tag"] != "div" or node["text"].strip()
                or style.keys() != {"width", "height", "selected"}
                or not re.fullmatch(r"\d+px", style["height"])
                or metrics(node).keys() != {"data-expected-width"}):
            raise ValueError("unsupported max-content host")
        children = [j for j, child in enumerate(nodes) if child["parent"] == i]
        if len(children) != 1:
            raise ValueError("expected a single block grid")
        j, = children
        child = styles[j]
        if (child.get("display") != "grid" or metrics(nodes[j]) or
                child.keys() - boxes.GRID - {"height", "max-height", "min-height"} or
                child.keys() & {"direction", "writing-mode"}):
            raise ValueError("nontrivial max-content child")
        tree[i] = dict(node, attrs={})
        tree[j] = dict(nodes[j], attrs={**nodes[j]["attrs"], **metrics(node)}, line=node["line"])
        computed[i] = {"height": style["height"]}
        computed[j] = dict(child, width="max-content", selected=True)
    return Layout(tree, computed)


def cases(nodes, styles):
    try:
        if nodes and nodes[0].get("viewport_body"):
            layout = _viewport(nodes, styles)
        elif any(node.get("style_changes") for node in nodes):
            layout = _max_content(nodes, styles)
        else:
            layout = PositionedLayout(nodes, intrinsic_hosts(nodes, styles))
    except ValueError as error:
        yield unsupported(1, str(error))
        return
    results = list(layout.cases())
    if any("offset_assertions" in node for node in nodes):
        try:
            layout_relations.attach(layout, results)
        except ValueError as error:
            yield unsupported(1, str(error))
            return
    yield from results
    for index, node in enumerate(nodes):
        if "column_assertion" not in node:
            continue
        if (index or len(results) != 1 or results[0]["kind"] != "geometry"
                or any(n["parent"] < 0 for n in nodes[1:]) or not styles[0].get("selected")
                or styles[0].get("display") != "grid"):
            yield unsupported(node["line"], "ambiguous checkLayout computed-style target")
            continue
        grid, = results
        yield case(node["line"], "resolved", grid["declarations"], "grid-template-columns",
                   node["column_assertion"], context=grid["context"], children=grid["children"])
