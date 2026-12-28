"""Empty, layout-contained, clipped and SVG-bearing Grid Lane roots."""
import re

from . import boxes, diagram, reference
from .parsing_cases import case
from .reftest_header import DiagramFixture, caption, stylesheet

EMPTY = re.compile(r"grid-lanes/(?:row|column)-empty-grid-lanes-container-001\.html")
PANELS = "grid-lanes/grid-lanes-not-inhibited-001.html"
SVG = "grid-lanes/grid-lanes-columns-item-containing-block-is-grid-content-width.html"


class Roots(DiagramFixture):
    tags = DiagramFixture.tags | {"svg"}

    def handle_starttag(self, tag, attrs):
        super().handle_starttag(tag, attrs)
        if tag == "grid":
            self.nodes[-1]["space_before"] = self._top_space
            self._top_space = False
        if tag == "svg":
            data = dict(attrs)
            if (len(attrs) != 4 or data.keys() != {"style", "width", "height", "viewbox"} or
                    any(not re.fullmatch("[1-9][0-9]{0,2}", data[k]) for k in ("width", "height")) or
                    not re.fullmatch("0 0 [1-9][0-9]{0,2} [1-9][0-9]{0,2}", data["viewbox"])):
                raise ValueError("invalid SVG dimensions or viewBox")
            node = self.nodes[-1]
            node["empty_svg"] = "http://www.w3.org/2000/svg"
            node["attrs"].update(width=data["width"], height=data["height"], viewBox=data["viewbox"])


def source(path, grid):
    f = Roots(path, grid)
    if (f.executable or f.loose_text or f.stack or f.special or any(f.document_attrs.values()) or
            any("image" in node for node in f.nodes)):
        raise ValueError("unsupported Grid Lane root document")
    return dict(selector="*", css=stylesheet(f.css), nodes=f.nodes, images={}, check_wrapper=True)


def _empty(nodes, styles, ref, css, name):
    # A reference containing just a caption is not a general blank
    # reference. Require the complete matching caption and an otherwise
    # unstyled, truly empty tested root, then verify its native advance.
    if (len(nodes) != 2 or len(ref) != 1 or caption(nodes, styles)[1] != 1 or
            nodes[0]["text"] != ref[0]["text"] or ref[0]["tag"] != "p" or styles[0] != css[0] or
            not ref[0]["text"].strip() or ref[0]["attrs"] or nodes[0]["attrs"] or
            nodes[1]["tag"] != "div" or nodes[1]["text"] or nodes[1]["attrs"].keys() - {"class"} or
            styles[1] != {"display": "grid-lanes", "selected": True}):
        raise ValueError("different caption or nonempty Grid Lane root")
    ctx = boxes.root_box(styles[1], {}) | dict(grid_profile=1, lane_tree=True)
    return case(nodes[1]["line"], "reftest", boxes.template(styles[1]), "lane-frame",
                context=ctx, children=[], empty_lane_root=True, reference=name)


def _panels(nodes, styles, lane):
    starts = [i for i, node in enumerate(nodes) if node["parent"] == -1]
    display = "inline-grid-lanes" if lane else "inline-grid"
    if len(starts) != 4 or any(n["text"].strip() for n in nodes):
        raise ValueError("unexpected inline lane panel flow")
    for i, end in zip(starts, [*starts[1:], len(nodes)], strict=True):
        root, s = nodes[i], styles[i]
        if (root["tag"] != "grid" or s.get("display") != display or s.get("vertical-align") != "top" or
                s.keys() - boxes.GRID - reference.BORDER - {"contain", "overflow-x", "overflow-y",
                                                           "selected", "vertical-align"} or
                s.get("contain") not in (None, "layout") or s.get("overflow-x") not in (None, "hidden") or
                s.get("overflow-x") != s.get("overflow-y") or
                any(n["tag"] != "item" or n["parent"] != i for n in nodes[i+1:end]) or
                any(t.keys() != {"width", "height", "background-color", "selected"} for t in styles[i+1:end])):
            raise ValueError("unexpected containment or overflow panel")
        tree = [root, *(dict(n, parent=0) for n in nodes[i+1:end])]
        frame = {k: v for k, v in s.items() if k not in ("overflow-x", "overflow-y", "contain")}
        row = diagram.request(tree, [dict(frame, display="inline-grid"), *styles[i+1:end]], 0)
        if "overflow-x" in s:
            row["context"]["hidden"] = True
        if lane:
            row["context"].update(grid_profile=1, lane_tree=True)
            row["declarations"] = boxes.declarations(s, boxes.GRID | {"contain"})
        yield row | dict(property="lane-frame"), root["space_before"]


def _svg(nodes, styles, ref, css, name):
    if (caption(nodes, styles) != caption(ref, css) or
            [(n["tag"], n["parent"]) for n in nodes] != [("p", -1), ("grid", -1), ("svg", 1)] or
            any(n["text"].strip() for n in nodes[1:]) or
            styles[1].keys() != {"display", "selected", "grid-template-rows"} or
            styles[1]["display"] != "grid-lanes"):
        raise ValueError("expected a caption and an empty SVG item")
    s, attrs = styles[2], nodes[2]["attrs"]
    if (s.keys() != {"selected", "width", "height", "max-width", "background-color", "overflow-x", "overflow-y"}
            or s["width"] != "100%" or s["overflow-x"] != "hidden" or s["overflow-y"] != "hidden"):
        raise ValueError("unexpected SVG sizing or clipping")
    w, h = map(int, attrs["viewBox"].split()[2:])
    asset = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{attrs["width"]}" '
             f'height="{attrs["height"]}" viewBox="{attrs["viewBox"]}"></svg>')
    leaf = boxes.dimensions(s) | dict(view_width=w, view_height=h, natural_width=int(attrs["width"]),
                                      natural_height=int(attrs["height"]))
    diagram.decorate(nodes[2], {k: v for k, v in s.items() if not k.startswith("overflow-")}, leaf, False)
    ctx = boxes.root_box(styles[1], {}) | dict(grid_profile=1)
    return case(nodes[1]["line"], "reftest", boxes.template(styles[1]), "empty-svg-item",
                context=ctx, children=[leaf], to=asset, reference=name, expected_rectangles=reference.rectangles(ref, css))


def requests(nodes, styles, ref, css, name, path, flush):
    if flush:
        raise ValueError("unexpected root margins")
    if EMPTY.fullmatch(path):
        return [_empty(nodes, styles, ref, css, name)]
    if path == SVG:
        return [_svg(nodes, styles, ref, css, name)]
    rows = []
    for (row, space), (target, match_space) in zip(_panels(nodes, styles, True), _panels(ref, css, False), strict=True):
        if space != match_space:
            raise ValueError("different inline panel spacing")
        rows.append(row | dict(frame_index=len(rows), reference=name, reference_case=target, alignment_frame=True))
    return rows
