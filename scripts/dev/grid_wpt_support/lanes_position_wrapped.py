"""Lane descendants against an independent ordinary Grid with matching inert layers."""
from . import boxes, protocol, reference
from .lanes_diagram import EDGES, MARGINS

LABEL = reference.TEXT | {"text-align", "align-items", "justify-content"}
STYLE = LABEL | EDGES | {"background-color"}
ITEM = STYLE | (boxes.ITEM-{"order", "aspect-ratio"}) | {"width", "height", "position", *reference.SIDES}
ROOT = MARGINS | STYLE | boxes.GRID | {"width", "height", "position"}


def _visible(s):
    return {k: v for k, v in s.items() if k in STYLE}


def _edge(s, axis):
    return boxes.px(s.get("padding-"+axis, "0px")) + boxes.px(s.get(f"border-{axis}-width", "0px"))


def _offset(s, side):
    return boxes.px(s.get("margin-"+side, "0px"))


def _child(s, root, parent):
    if (s.keys()-ITEM or s.get("position") not in (None, "absolute", "fixed")
            or s.get("display") not in (None, "flex")):
        raise ValueError("unsupported positioned Grid child")
    fixed = s.get("position") == "fixed"
    child = boxes.dimensions(dict(s, position="absolute") if fixed else s)
    if fixed:
        # The top block margin collapses with the body's default 8px,
        # while the left margin is additive. The outer border prevents
        # inner margin collapse. Fixed boxes have explicit x/y insets.
        if any(not s.keys() & set(sides) for sides in boxes.SIDES.values()):
            raise ValueError("ambiguous static fixed origin")
        x = 8+_offset(parent, "left")+_edge(parent, "left")+_offset(root, "left")
        y = max(8, _offset(parent, "top"))+_edge(parent, "top")+_offset(root, "top")
        child.update(absolute=True, fixed=True, cb_x=-x, cb_y=-y, cb_width=800, cb_height=600)
    elif child.get("absolute") and "position" not in root:
        if parent.get("position") != "relative":
            raise ValueError("unknown external lane containing block")
        if "height" in parent:
            height = boxes.px(parent["height"])
        else:
            # The only auto wrapper holds an empty row of auto tracks;
            # no normal-flow item can contribute to its block size.
            if not {"left", "top", "width", "height"} <= s.keys():
                raise ValueError("ambiguous auto wrapper height")
            height = _edge(root, "top")+_edge(root, "bottom")
        child.update(cb_x=-_offset(root, "left"), cb_y=-_offset(root, "top"),
                     cb_width=boxes.px(parent["width"]), cb_height=height)
    return child


def _tree(nodes, css, root_case):
    parent, root = dict(css[0]), css[1]
    if (root.keys()-ROOT or root.get("position") not in (None, "relative")
            or parent.keys()-ROOT or "display" in parent or "background-color" in root
            or any(_edge(parent, d) <= 0 for d in reference.SIDES)):
        raise ValueError("unknown lane wrapper")
    if "width" not in parent:
        w = 784-sum(_edge(parent, d)+_offset(parent, d) for d in ("left", "right"))
        parent["width"] = f"{w}px"
    row = root_case(nodes[1], root, parent)
    k = 2
    while k < len(nodes):
        n, s = nodes[k], css[k]
        if n["parent"] != 1:
            raise ValueError("not a direct child of the positioned lane root")
        item = _child(s, root, parent)
        row["children"].append(item)
        j = k+1
        if j == len(nodes) or nodes[j]["parent"] == 1:
            k = j
            continue
        if (nodes[j]["parent"] != k or "position" in s or n["text"].strip()
                or not s.keys() & {"width", "height"}):
            raise ValueError("unsupported static item")
        dx = dy = 0
        if css[j].get("position") is None:
            block = css[j]
            if (block.keys()-EDGES-{"width", "height", "background-color", "selected"}
                    or j+1 == len(nodes) or nodes[j+1]["parent"] != j or nodes[j]["text"].strip()
                    or any(not block[axis].endswith("px") for axis in ("width", "height") if axis in block)):
                raise ValueError("unexpected nested block")
            dx, dy = _edge(block, "left"), _edge(block, "top")
            j += 1
        if css[j].get("position") != "absolute" or nodes[j]["text"].strip():
            raise ValueError("expected a positioned leaf")
        leaf = _child(css[j], root, parent)
        if "cb_width" in leaf:
            # Both explicit offsets are relative to the outer wrapper;
            # a static intermediate box cannot move or size this leaf.
            if not {"top", "left", "width", "height"} <= leaf.keys():
                raise ValueError("ambiguous external descendant")
            row["children"].append(leaf)
        else:
            item.update(block_anchor=True, extra_x=dx, extra_y=dy, children=[leaf])
        k = j+1
    return row


def pair(nodes, styles, ref, css, root_case):
    if (len(nodes) < 3 or len(ref) != len(nodes) or [n["parent"] for n in nodes[:2]] != [-1, 0]
            or nodes[0]["text"].strip()
            or styles[0] != css[0] or styles[1].get("display") != "grid-lanes" or css[1].get("display") != "grid"
            or any(n["tag"] != "div" for n in nodes+ref)):
        raise ValueError("mismatched outer positioning wrapper")
    for k, (n, s, m, t) in enumerate(zip(nodes, styles, ref, css, strict=True)):
        if n["parent"] != m["parent"] or n["text"].strip() != m["text"].strip():
            raise ValueError("unpaired positioned label or wrapper")
        if k == 1:
            if any(s.get(key) != t.get(key) for key in (STYLE-{"display"}) | MARGINS):
                raise ValueError("different grid decorations")
        elif (_visible(s) != _visible(t) or s.get("position") != t.get("position")
              or n["parent"] > 1 and "position" not in s and s != t):
            raise ValueError("unpaired inert paint or nested block")
        if n["text"].strip() and (s.get("font-family") != "monospace" or
                not s.keys() & {"width", "height"} or not t.keys() & {"width", "height"}):
            raise ValueError("text can affect positioned sizing")
    row, other = _tree(nodes, styles, root_case), _tree(ref, css, root_case)
    if protocol.request(0, row) == protocol.request(0, other):
        raise ValueError("identical Grid and Grid-lanes request")
    return row | dict(reference_case=other, matched_labels=[n["text"].strip() for n in nodes])
