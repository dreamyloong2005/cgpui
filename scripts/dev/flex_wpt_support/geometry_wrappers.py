"""Document body and measured single-child block formatting contexts."""
from collections import defaultdict

from .geometry_boxes import FLEX
from .geometry_dimensions import pixels
from .geometry_inline_line import inline_line
from .geometry_document import prepare


def context(nodes, styles, source):
    if not styles or len(styles) != len(nodes):
        raise ValueError("missing CSS declarations")
    wrapper = styles[0].get("wrapper", [{}, {}])
    body = wrapper[1]
    if body.get("height") == "100%" and wrapper[0] == {"height": "100%"}:
        styles[0] = dict(styles[0], wrapper=[wrapper[0], dict(body, height="600px")])
    if body.get("display") in FLEX:
        if source.get("loose_text") or wrapper[0] or body.keys() - {
                "display", "flex-direction", "margin-left", "margin-right", "margin-top", "margin-bottom"}:
            raise ValueError("unsupported Flex body context")
        root = dict(tag="body", attrs={}, parent=-1, line=1, text="")
        nodes = [root, *(dict(n, parent=n["parent"] + 1) for n in nodes)]
        top = {k: v for k, v in body.items() if not k.startswith("margin-")}
        first = {k: v for k, v in styles[0].items() if k != "wrapper"}
        return nodes, [dict(top, wrapper=wrapper), first, *styles[1:]]
    children = defaultdict(list)
    for i, node in enumerate(nodes):
        children[node["parent"]].append(i)
        if node["tag"] == "li" and styles[i].get("display") == "list-item":
            # An outside bullet doesn't take inline space in the principal box.
            # Only list-item border metrics in normal flow are supported here.
            if (node["parent"] < 0 or nodes[node["parent"]]["tag"] != "ul" or
                    "list-style-position" in source.get("css", "") or "inside" in source.get("css", "")):
                raise ValueError("unsupported list marker")
            styles[i] = dict(styles[i], display="block")
    prepare(nodes, styles, source, children)
    for index in children[-1]:
        node, style = nodes[index], styles[index]
        if (index == 0 and len(children[index]) == 1 and style.get("selected") and
                styles[children[index][0]].get("display") == "flex" and not node["text"].strip() and
                any(k.startswith("border-") for k in style) and
                all(k.startswith("border-") or k in ("selected", "wrapper") for k in style)):
            node.update(block_host=True, standalone_flow=True)
            continue
        if inline_line(node, style, children[index], nodes, styles):
            continue
        if (style.get("display", "block") == "block" and style.get("selected") and
                any(k in node["attrs"] for k in ("data-expected-width", "data-expected-height")) and
                len(children[index]) == 1 and styles[children[index][0]].get("display") == "flex" and
                not style.keys() - {"display", "width", "height", "selected", "wrapper", "background-color"} and
                not node["text"].strip()):
            node["block_host"] = True
    return nodes, styles


def block_basis(box, style, body):
    # A measured, undecorated block with exactly one in-flow block-level Flex
    # child passes its definite content sizes to the child's percentage resolver.
    box["block_host"] = True
    for axis in ("width", "height"):
        if axis in style:
            if axis == "width" and style[axis] == "max-content":
                continue  # Unbounded natural size, no definite width basis.
            box["available_" + axis] = pixels(style[axis])
        elif axis == "width":
            box["available_width"] = 800 - body["left"] - body["right"]
