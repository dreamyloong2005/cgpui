"""Inline numbered lanes: compare complete native frames in both directions."""
import re

from . import boxes, diagram, lanes_diagram, lanes_placement_stacks
from .reftest_header import DiagramFixture, stylesheet

PATH = re.compile(r"grid-lanes/item-placement/grid-lanes-item-placement-00[4-7]\.html")
FONT = {"font-family": "monospace", "font-size": "15px", "line-height": "15px", "selected": True}


class Strip(DiagramFixture):
    tags = DiagramFixture.tags | {"flex"}


def source(path, grid):
    f = Strip(path, grid)
    if (f.stack or f.executable or f.special or f.loose_text or any(f.document_attrs.values()) or
            any(n["tag"] not in ("item", "flex", "grid", "div") for n in f.nodes)):
        raise ValueError("unexpected inline placement gallery")
    return dict(selector="*", css=stylesheet(f.css), nodes=f.nodes, check_wrapper=True, images={})


def _stack(nodes, styles):
    for i, (node, style) in enumerate(zip(nodes, styles, strict=True)):
        if node["tag"] == "div":
            if (style.get("display", "block") not in ("grid", "block") or
                    [x["tag"] for x in nodes if x["parent"] == i] != ["flex"]):
                raise ValueError("unexpected numbered reference wrapper")
            # The single auto-width block fills the wrapper's inline axis.
            style["display"] = "grid"
        if node["tag"] != "flex":
            continue
        if (style.pop("flex-direction", "") != "column" or style.pop("height", "") != "fit-content" or
                style.get("display") != "flex" or style.get("row-gap") != "1px"):
            raise ValueError("expected intrinsic column of labels")
        # A fit-content-height flex column in an indefinite auto row
        # stacks all unbreakable lines, keeping each item's padding.
        style.update(display="grid")
        style.update({"align-self": "start", "grid-auto-rows": "max-content",
                      "grid-template-columns": "minmax(0px, 1fr)"})
        for j, child in enumerate(nodes):
            if child["parent"] != i:
                continue
            if child["tag"] != "item":
                raise ValueError("unexpected flex reference child")
            for key in lanes_placement_stacks.PLACEMENT:
                styles[j].pop(key, None)
            # Cyclic main percentages cannot resolve against this
            # indefinite flex box. No other flex basis participates.
            if styles[j].get("height") == "calc(100% - 2px)":
                del styles[j]["height"]


def _parts(nodes, styles, lane):
    roots = [i for i, n in enumerate(nodes) if n["parent"] == -1]
    if len(roots) not in (2, 6, 8):
        raise ValueError("invalid placement strip size")
    for start, end in zip(roots, [*roots[1:], len(nodes)], strict=True):
        shell = {}
        if nodes[start]["tag"] == "div":
            shell = styles[start]
            if (shell != FONT | {"direction": "rtl"} or nodes[start]["text"].strip() or
                    start+1 >= end or nodes[start+1]["parent"] != start):
                raise ValueError("unexpected rtl holder")
            start += 1
        tree = [dict(nodes[start], parent=-1)]
        tree.extend(dict(n, parent=n["parent"]-start) for n in nodes[start+1:end])
        css = [dict(s) for s in styles[start:end]]
        root = css[0]
        if (tree[0]["tag"] != "grid" or root.get("display") != ("inline-grid-lanes" if lane else "inline-grid") or
                root.get("grid-template-columns") != "repeat(4, 20px)" or root.get("column-gap") != "2px" or
                any(n["parent"] < 0 for n in tree[1:]) or
                any(s.get(k) != v for s in css for k, v in FONT.items()) or
                any(s.get("direction") != root.get("direction") for s in css)):
            raise ValueError("unexpected placement strip context")
        labels = [n["text"].strip() for n in tree if n["tag"] == "item"]
        if sorted(labels) != list("123456"):
            raise ValueError("unexpected placement strip digits")
        if len(roots) > 2:
            # The first three or four single-track items include an
            # unpadded digit in an empty track, so the highest first
            # baseline is shared by every panel. The reference aligns
            # all its identical outer top edges via text-top instead.
            if lane:
                leading = css[1:5] if all("padding-top" in s for s in css[1:4]) else css[1:4]
                if (len(css) != 7 or all("padding-top" in s for s in leading) or
                        any(s.keys() & boxes.ITEM for s in leading)):
                    raise ValueError("unknown first placement baseline")
            elif root.pop("vertical-align", "") != "text-top":
                raise ValueError("unknown reference panel alignment")
        if lane:
            row = lanes_diagram.request(tree, css, 0, True)
        else:
            _stack(tree, css)
            row = diagram.request(tree, css, 0, flush=True)
        yield (shell, root.get("direction")), row | dict(property="lane-frame")


def requests(test, styles, ref, css, name):
    rows = []
    for (a, row), (b, target) in zip(_parts(test, styles, True), _parts(ref, css, False), strict=True):
        if a != b:
            raise ValueError("different inline placement directions")
        rows.append(row | dict(reference=name, reference_case=target, frame_index=len(rows)))
    return rows
