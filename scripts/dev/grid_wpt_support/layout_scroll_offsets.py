"""Static scrollports and percentage-offset descendants for native Grid."""
from hashlib import sha256
import re

from . import boxes
from .measurements import Layout, metrics

RELATIVE = "relative-grandchild-scrollable-overflow.html"
STICKY = "alignment/grid-{}-axis-alignment-sticky-positioned-items-{}.html"
DIGESTS = {
    STICKY.format("row", "001"): "92aeb4e7b1f46d9dd9f07c1b3b1e3d89edfc8edea71a24d3f3e8bbcd68ba33d2",
    STICKY.format("row", "002"): "1729e3bcc3b7c29185aefc9e24daf35b37dadde2720c65ef5a1a6fd3a318c703",
    STICKY.format("column", "001"): "d156607b86484a1f3d94732c167cc40c2ac6060abd3d27b6578a2d4def149de5",
    STICKY.format("column", "002"): "52f843b2b5d54d24503d573168cd1d34b20d91fae7327310abc289ed71e8cd25",
    RELATIVE: "dc4246de831c187ee44d96799afeb721902c037fa6b4dcbf2f6f33d39f2ff17b",
}
AUTO = {"overflow-x": "auto", "overflow-y": "auto"}


def _sticky(nodes, styles):
    # At zero scroll the outer viewport starts before the Grid by one
    # leading block (vertical) or one left float (horizontal). A Grid
    # which scrolls itself instead supplies its own padding-box origin.
    outer, spacer = styles[:2]
    x = "width" in outer
    axis, side = ("width", "left") if x else ("height", "top")
    if (not AUTO.items() <= outer.items() or axis not in spacer
            or x != (spacer.get("float") == "left") or nodes[1]["parent"] != 0):
        raise ValueError("unrecognized sticky viewport")
    computed = styles.copy()
    ports = {}
    for i, (node, style) in enumerate(zip(nodes, styles, strict=True)):
        if style.get("selected"):
            local = AUTO.items() <= style.items()
            if (node["parent"] != 0 or style.get("display") != "grid" or style.get("position") != "relative"
                    or axis not in style or "writing-mode" in style or "direction" in style
                    or x and styles[i-1] != spacer):
                raise ValueError("unrecognized sticky grid")
            if local:
                computed[i] = {**style, "overflow-x": "hidden", "overflow-y": "hidden"}
            origin = 0 if local else -boxes.px(spacer[axis])
            extent = boxes.px((style if local else outer)[axis])
            ports[i] = {"sticky_x" if x else "sticky_y": origin, "sticky_" + axis: extent}
        if style.get("position") == "sticky":
            if (node["parent"] not in ports or not re.fullmatch(r"\d+px", style.get(side, ""))
                    or style.keys() - boxes.ITEM - {"position", "width", "height", "background-color", side}
                    or metrics(node).keys() != {"data-offset-x", "data-offset-y"}):
                raise ValueError("unrecognized sticky item")
            # Share the ordinary in-flow wire format, retaining the
            # non-auto side even when its specified offset is zero.
            computed[i] = dict(style, position="relative")
    layout = Layout(nodes, computed)
    rows = list(layout.cases())
    for (i, port), row in zip(ports.items(), rows, strict=True):
        if row["kind"] != "geometry" or row["line"] != nodes[i]["line"]:
            raise ValueError("missing sticky grid")
        for j, box in zip(layout.children[i], row["children"], strict=True):
            if styles[j].get("position") == "sticky":
                box.update(port)
    return rows


class _Overflow(Layout):
    def item(self, n, indices):
        j, = self.children[n]
        leaf = self.styles[j]
        if (self.children[j] or self.styles[n].keys() - {"grid-row-start"}
                or leaf.get("position") != "relative" or self.nodes[j]["text"].strip()
                or leaf.keys() - {"position", "height", "background-color", "top", "bottom"}
                or not re.fullmatch(r"\d+px", leaf.get("height", ""))
                or len(leaf.keys() & {"top", "bottom"}) != 1
                or not re.fullmatch(r"-?\d+%", leaf.get("top", leaf.get("bottom")))):
            raise ValueError("expected one relative percentage-inset child")
        indices.extend([n, j])
        child = boxes.dimensions(leaf)
        child["width_percent"] = 100  # undecorated auto-width block
        return dict(boxes.dimensions(self.styles[n]), relative_host=True, children=[child])


def _relative(nodes, styles):
    # The unpadded external scroller has only one child, an equal-sized
    # non-clipping Grid. Its scrollHeight is exactly the Grid's propagated
    # overflow, including the relative child's actual translated bounds.
    layout = Layout(nodes, styles)
    tree, computed = nodes.copy(), styles.copy()
    for i, style in enumerate(styles):
        if not style.get("selected"):
            continue
        j, = layout.children[i]
        root = styles[j]
        if (not AUTO.items() <= style.items() or not {"width", "height"} <= style.keys()
                or style.keys() - {"width", "height", "overflow-x", "overflow-y", "margin-bottom", "selected"}
                or root.keys() - {"display", "grid-template-columns", "grid-template-rows", "row-gap", "width", "height"}
                or root.get("display") != "grid" or any(root.get(k) != style[k] for k in boxes.SIDES)
                or metrics(nodes[i]).keys() != {"data-expected-scroll-height"} or metrics(nodes[j])):
            raise ValueError("expected an equal-sized scroll viewport")
        tree[i] = dict(nodes[i], attrs={})
        tree[j] = dict(nodes[j], attrs=metrics(nodes[i]), line=nodes[i]["line"])
        computed[j] = dict(root, selected=True)
    return list(_Overflow(tree, computed).cases())


def verify(path, name):
    if sha256(path.read_bytes()).hexdigest() != DIGESTS.get(name):
        raise ValueError("unreviewed scroll positioning fixture")


def cases(name, nodes, styles):
    return (_relative if name == RELATIVE else _sticky)(nodes, styles)
