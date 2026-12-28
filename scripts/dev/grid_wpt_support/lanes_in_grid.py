"""Native ordinary Grid parents with Grid Lanes subgrids, not a lanes root."""
from hashlib import sha256
import re

from . import backdrop, boxes, diagram, glyph_paint, lanes_nested, protocol, reference, shared_lane_alignment
from . import shared_lane_matrix
from .reftest_edges import Document
from .reftest_header import stylesheet

BASE = "grid-lanes/subgrid/grid-lanes-subgridded-to-grid/"
PATH = re.compile(BASE + r"(?:column|row|track-sizing|alignment)/[^/]+\.html")
UPDATES = {
    BASE+"column/grid-lanes-subgrid-003.html": "0932ec8b2df7ba2f7044d2761d911559ec4e4018f8fd053924816850176924c6",
    BASE+"row/grid-lanes-subgrid-003.html": "933921ebd39b7a302c0bba9005703233d8b3b806f56b3a85f507fc8f34bd156f",
}


def source(path, grid):
    if sha256(path.read_bytes()).hexdigest() != UPDATES.get(path.relative_to(grid).as_posix()):
        raise ValueError("unreviewed lane subgrid update")
    doc = Document(path, grid)
    if (doc.stack or doc.loose_text or doc.special or len(doc.scripts) != 1 or doc.scripts_seen != 1
            or doc.nodes[-5]["attrs"].get("id") != "relayout"
            or [n["attrs"].get("class") for n in doc.nodes[-4:]] != ["grid-lanes", "item"]*2):
        raise ValueError("missing shared lane relayout targets")
    ratios = re.findall(r"items\[\d\]\.style\.aspectRatio = '([0-9.]+)'", doc.scripts[0])
    if len(ratios) != 2:
        raise ValueError("missing ratio updates")
    doc.nodes[-5]["lane_ratios"] = [float(r) for r in ratios]
    return dict(selector="*", css=stylesheet(doc.css), nodes=doc.nodes, images=[], check_wrapper=True)


class SharedTree(diagram.Diagram):
    def item(self, n, indices):
        style = self.styles[n]
        if style.get("display") != "grid-lanes":
            return super().item(n, indices)
        axes = [k for k in ("grid-template-columns", "grid-template-rows") if k in style]
        if (len(axes) != 1 or style[axes[0]] != "subgrid"
                or self.nodes[n]["text"].strip() or style.get("position") not in (None, "relative")
                or style.keys() & {"contain", "container-type", "grid-template-areas"}):
            raise ValueError("expected a shared lane axis with ordinary children")
        indices.append(n)
        box = boxes.dimensions(style)
        parent = self.styles[self.nodes[n]["parent"]]
        for name, default in (("direction", "ltr"), ("writing-mode", "horizontal-tb")):
            if style.get(name) != parent.get(name):
                box["declarations"] += ";" + name + ":" + style.get(name, default)
        box["template"] = boxes.declarations(style, boxes.GRID | {"fit-tolerance"})
        # Already in the nested template, not a painting property.
        self.styles[n] = {k: v for k, v in style.items() if k != "fit-tolerance"}
        return box | {"children": self.items(n, indices)}


def _prepare(style):
    # Transparent solid borders on an unpainted subgrid still participate
    # in sizing and propagation. Keep their thickness in the padding inset.
    sides = [side for side in reference.SIDES if "border-"+side+"-width" in style]
    if not sides or not all(style.get("border-"+s+"-color") == "rgba(0, 0, 0, 0)" for s in sides):
        return style
    if (style.get("display") not in ("grid", "grid-lanes") or "background-color" in style
            or "box-sizing" in style or "position" in style):
        raise ValueError("unsupported transparent border context")
    style = style.copy()
    for side in sides:
        prefix = "border-"+side
        if style.pop(prefix+"-style", "") != "solid":
            raise ValueError("non-solid subgrid border")
        del style[prefix+"-color"]
        key = "padding-"+side
        size = boxes.px(style.get(key, "0px")) + boxes.px(style.pop(prefix+"-width"))
        style[key] = f"{size:g}px"
    return style


def _parts(nodes, styles, flush, lanes):
    roots = [i for i, n in enumerate(nodes) if n["parent"] == -1]
    if not roots or roots[0] or len(nodes) != len(styles):
        raise ValueError("missing ordinary parent")
    for start, stop in zip(roots, [*roots[1:], len(nodes)], strict=True):
        tree = backdrop._slice(nodes, start, stop, 0)
        css = [_prepare(s) for s in styles[start:stop]]
        outer = css[0] = css[0].copy()
        if (outer.get("display") != "inline-grid" or outer.get("vertical-align") not in (None, "top")
                or outer.keys() & {"direction", "writing-mode", "position", "float"}
                or any("image" in node or node["tag"] not in ("grid", "item", "subgrid", "div") for node in tree)
                or any(s.get("display") == "grid-lanes" for s in css) != lanes):
            raise ValueError("unsupported ordinary parent or ambiguous shared tree")
        margins = [boxes.px(outer.pop("margin-"+s, "0px")) for s in reference.SIDES]
        if any(not float(v).is_integer() or v < 0 for v in margins):
            raise ValueError("nonintegral inline margins")
        def build(styles):
            return diagram.request(tree, styles, 0, flush=flush, diagram_type=SharedTree)
        row = lanes_nested.units(css, 0, build) if any("native-width-ch" in s for s in css) else build(css)
        if lanes:
            row["context"].update(ordinary_grid_root=True, grid_profile=1)
            if "lane_ratios" in tree[0]:
                if start+5 != len(nodes) or len(row["children"]) != 2:
                    raise ValueError("unmatched shared lane relayout")
                row["context"]["update_ratios"] = True
                for child, ratio in zip(row["children"], tree[0]["lane_ratios"], strict=True):
                    if ("display:grid-lanes" not in child.get("template", "").split(";")
                            or len(child["children"]) != 1
                            or "aspect-ratio:" not in child["children"][0]["declarations"]):
                        raise ValueError("unexpected nested relayout item")
                    child["children"][0]["updated_ratio"] = ratio
        row["property"] = "grid-panel"
        yield row, (margins, outer.get("vertical-align"), tree[0].get("space_before"))


def requests(test, styles, ref, css, name, flush):
    if any(s.get("display") == "contents" for s in styles):
        return [shared_lane_matrix.pair(test, styles, ref, css, name, flush, SharedTree)]
    if "/alignment/" in name:
        if any(s.get("display") == "inline-block" for s in css):
            return shared_lane_alignment.fixed(test, styles, ref, css, name, flush, _parts)
        css = shared_lane_alignment.strips(ref, css)
    results = []
    for (row, flow), (target, match) in zip(_parts(test, styles, flush, True),
                                            _parts(ref, css, flush, False), strict=True):
        if flow != match or protocol.request(0, row) == protocol.request(0, target):
            raise ValueError("different panel contexts or equivalent requests")
        if glyph_paint.has_labels(row) != glyph_paint.has_labels(target):
            raise ValueError("missing matching native label panel")
        row.update(reference=name, reference_case=target, panel_margins=flow[0], panel_index=len(results),
                   inline=True, compare_baseline=flow[1] is None, label_panel=glyph_paint.has_labels(row))
        results.append(row)
    return results
