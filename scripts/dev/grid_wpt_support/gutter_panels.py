"""Pinned subgrid gutter diagrams; compare every panel, including its client frame."""
import math

from . import boxes, grid_panels, protocol, reference
from .fieldset import Document
from .parsing_cases import case
from .scroll_paint import DX, DY, MODES

LANE = "grid-lanes/subgrid/grid-subgridded-to-grid-lanes/"
DIGESTS = {
    "subgrid/scrollbar-gutter-001-ref.html": "f9e46babf352e8fc694a6ed9306343570e2072d7c5d14a9a1c45b92f3715ca32",
    "subgrid/scrollbar-gutter-001.html": "2424fd0514b1e309765a5f7ed76c2eccafe8f9159cd487644e8c0ef37baa063b",
    "subgrid/scrollbar-gutter-002.html": "9024e201ca44ff658da800adee1637924434ba2aea7403ef9066bd5b5db8d6d3",
    LANE+"column-scrollbar-gutter-001.html": "9fc554dfc44e77dba14f120213fd85ce7f5cd44752bb2eef4c1829b5c0368e5b",
    LANE+"column-scrollbar-gutter-002.html": "deb58856378d9ede25e58e452bd45d3a47e65ded4d846711b7ae4d3d2b66f7f7",
    LANE+"row-scrollbar-gutter-001-ref.html": "95c51ae4b6ebac14b6070a64885ed738a95717a278b20c826efbed505f1d181f",
    LANE+"row-scrollbar-gutter-001.tentative.html": "d3d622c4fdc80b1d09b3c5e4868d38a967cd45e243609b7291206badd6656f94",
    LANE+"row-scrollbar-gutter-002-ref.html": "c37b442bc74ef0829725b01739f1f72128b878a07eaad3dcc9760ad7521e2fdc",
    LANE+"row-scrollbar-gutter-002.tentative.html": "d6b4d1ad11b02b3817a016b5ea7f3b77ad360aafe2feb96bf1b13fc8f09f02e6",
}
NAMES = {name for name in DIGESTS if not name.endswith("-ref.html")}
COLORS = {"green": (0, 128, 0), "blue": (0, 0, 255)}
# Both documents force classic root scrollbars. The two top-aligned
# siblings per group must fit beside one another without wrapping.
AVAILABLE = 800 - 2*8 - DX


def _panels(doc):
    if doc.rules[":root"] != {"overflow": "scroll"}:
        raise ValueError("missing root scrollbar trigger")
    text = []
    for i, n in enumerate(doc.nodes):
        if n["parent"] != -1:
            continue
        if n["tag"] == "p":
            text.append((i, n["text"]))
            continue
        tree = doc.nodes[i:i+3]
        if (len(tree) != 3 or [t["parent"] for t in tree] != [-1, i, i+1] or
                tree[1]["tag"] not in ("div", "fieldset") or any(t["text"].strip() for t in tree)):
            raise ValueError("invalid gutter tree")
        outer, child, leaf = map(doc.style, tree)
        if tree[1]["tag"] == "fieldset" and any(child.pop(k, None) != "0" for k in ("padding", "border", "margin")):
            raise ValueError("unresolved fieldset reset")
        yield list(text), n["line"], tree[1]["tag"], outer, child, leaf


def _physical(vertical, inline, block):
    w, h = (block, inline) if vertical else (inline, block)
    return {key: boxes.px(size) for key, size in (("width", w), ("height", h)) if size}


def _border(outer):
    size, style, color = outer["border"].split()
    if style != "solid" or outer["vertical-align"] != "top":
        raise ValueError("unexpected gutter frame")
    return boxes.px(size), COLORS[color]


def _native(panel):
    _, line, tag, outer, child, leaf = panel
    size, border = _border(outer)
    vertical = outer.get("writing-mode") == "vertical-rl"
    rows = child.get("grid-template-rows") == "subgrid"
    lanes = "lanes" in outer["display"]
    ctx = _physical(vertical, outer.get("inline-size"), None)
    ctx.update(grid_profile=int(lanes or "grid-lanes-direction" in outer), outer_lanes=lanes,
               shared_rows=rows, available_width=AVAILABLE, bar_width=DX, bar_height=DY)
    ctx.update({"border_" + side: size for side in reference.SIDES})
    ctx.update(zip(("stroke_r", "stroke_g", "stroke_b"), border))
    css = boxes.declarations(outer, boxes.GRID | {"grid-lanes-direction"})
    nested = boxes.declarations(child, boxes.GRID | {"grid"})
    if vertical:
        nested += ";writing-mode:vertical-rl"
    if tag == "fieldset":
        nested += ";min-inline-size:min-content"
    sub = _physical(vertical, None, child["block-size"])
    sub.update(template=nested, fieldset=tag == "fieldset", overflow_mode=MODES[child["overflow"]],
               stable=child.get("scrollbar-gutter") == "stable", scrollable_x=True, scrollable_y=True)
    item = _physical(vertical, leaf["inline-size"], leaf["block-size"])
    item.update(zip(("fill_r", "fill_g", "fill_b"), COLORS[leaf["background"]]))
    sub["children"] = [item]
    return case(line, "reftest", css, "gutter-panel", context=ctx, children=[sub])


def _block(panel):
    # The independent inline-block has a single block child which fills
    # the available inline extent. Mandatory bars reserve both axes.
    _, _, tag, outer, child, leaf = panel
    if tag != "div" or outer["display"] != "inline-block" or "display" in child:
        raise ValueError("expected a block gutter reference")
    b, border = _border(outer)
    vertical = outer.get("writing-mode") == "vertical-rl"
    size = _physical(vertical, outer["inline-size"], child["block-size"])
    item = _physical(vertical, leaf["inline-size"], leaf["block-size"])
    w, h = size["width"], size["height"]
    forced = child["overflow"] == "scroll"
    stable = child.get("scrollbar-gutter") == "stable"
    cw = w - (DX if forced or stable and not vertical else 0)
    ch = h - (DY if forced or stable and vertical else 0)
    if item["width"] > cw or item["height"] > ch:
        raise ValueError("overflow needs block reference reflow")
    frame = dict.fromkeys(("border-"+s+"-style" for s in reference.SIDES), "solid")
    frame["color"] = f"rgb{border}"
    ink = reference.frame(frame, 0, 0, w+2*b, h+2*b, [b]*4)
    x = b + (cw-item["width"] if vertical else 0)
    ink.append([x, b, item["width"], item["height"], *COLORS[leaf["background"]]])
    return dict(expected_client=[b, b, cw, ch, int(forced), int(forced)], expected_frame=[w+2*b, h+2*b],
                expected_rectangles=ink)


def requests(grid, name, ref):
    test, target = [list(_panels(Document(grid, path, DIGESTS))) for path in (name, ref)]
    if len(test) != 6:
        raise ValueError("incomplete gutter panels")
    rows = []
    for i, (left, right) in enumerate(zip(test, target, strict=True)):
        if left[0] != right[0]:
            raise ValueError("mismatched gutter captions")
        row = _native(left)
        if right[3]["display"] == "inline-block":
            row.update(_block(right))
        else:
            row.update(reference_case=_native(right), compare_baseline=False)
        rows.append(row | dict(panel_index=i, reference=ref))
    return rows


def _read(value):
    head, sep, data = value.partition(" | ")
    frame = list(map(float, head.split()))
    if (not sep or len(frame) != 6 or not all(map(math.isfinite, frame)) or min(frame[:4]) <= 0
            or any(v not in (0, 1) for v in frame[4:])):
        raise ValueError("invalid gutter client rectangle")
    return frame, data


def compare(row, value, references):
    try:
        client, actual = _read(value)
        native = []
        if "reference_case" in row:
            if (len(references) != 1 or references[0][0] != "ok"
                    or protocol.request(0, row) == protocol.request(0, row["reference_case"])):
                raise ValueError("missing independent subgrid reference")
            target, expected = _read(references[0][1])
            native.append(("ok", expected))
        else:
            target = row["expected_client"]
        if client != target:
            return dict(status="failed", error="different gutter client", client=client, expected_client=target)
        result = grid_panels.compare(row, actual, native)
        if result.get("status") == "passed" and (result["frame"][0]*2 + 16 > AVAILABLE or result["frame"][1] > 120):
            raise ValueError("gutter panels might wrap or overlap")
        return result | dict(client=client, expected_client=target)
    except ValueError as error:
        return dict(status="failed", error=str(error))
