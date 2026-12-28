"""Paired orthogonal grids on an unwrapped, undecorated flex line."""
from . import boxes, lanes_baseline_ink as ink, lanes_baseline_lines as lines, reference
from .parsing_cases import case

MODES = {"vertical-rl", "vertical-lr", "sideways-rl", "sideways-lr"}
SWAP = {"width": "height", "height": "width", "min-width": "min-height", "min-height": "min-width"}


def _project(s, mode):
    if (s.get("writing-mode") != mode or s.keys() & {"direction", "position", "text-orientation"}
            or s.get("font-family") != "monospace" or any(k.startswith("margin-") for k in s)):
        raise ValueError("expected one common orthogonal writing mode")
    for key in ("border-{}-width", "border-{}-style", "border-{}-color", "padding-{}"):
        if len({s.get(key.format(side)) for side in reference.SIDES}) != 1:
            raise ValueError("asymmetric writing-mode frame")
    if not mode.startswith("sideways"):
        return s
    # In a homogeneous sideways formatting context the entire logical
    # drawing (including Latin ink) is a quarter turn of horizontal-tb:
    # (x,y) -> (H-y,x) for rl, (y,W-x) for lr. The CSS track axes do not
    # swap. Only physical dimensions and the final outer frame swap.
    return {SWAP.get(k, k): v for k, v in s.items() if k != "writing-mode"}


def panels(doc, styles, i, end, lanes):
    nodes, wrapper = doc["nodes"], styles[i]
    parts = [j for j in range(i+1, end) if nodes[j]["parent"] == i]
    if (wrapper.keys() - {"display", "column-gap", "row-gap", "margin-bottom", "selected"}
            or wrapper.get("display") != "flex" or len(parts) != 2 or parts[0] != i+1
            or boxes.px(wrapper.get("margin-bottom", "0px")) < 0):
        raise ValueError("unexpected orthogonal flex pair")
    gap = boxes.px(wrapper.get("column-gap", "0px"))
    if gap < 0 or wrapper.get("column-gap") != wrapper.get("row-gap"):
        raise ValueError("unexpected orthogonal flex gap")
    # The two siblings need the same cross size so flex stretch cannot
    # change either measurement. Only the writing direction may differ.
    signature = None
    for j, stop in zip(parts, [parts[1], end], strict=True):
        mode = styles[j].get("writing-mode")
        if mode not in MODES or stop <= j+1 or nodes[j]["tag"] != "div":
            raise ValueError("unexpected orthogonal panel")
        this = [(n["tag"], n["text"], n["parent"]-j if k else -1, s | {"writing-mode": mode[:-2]})
                for k, (n, s) in enumerate(zip(nodes[j:stop], styles[j:stop], strict=True))]
        if signature is not None and signature != this:
            raise ValueError("unequal flex stretch subjects")
        signature = this
        physical = [*styles[:j], *(_project(s, mode) for s in styles[j:stop])]
        tile = lines.grid(nodes, physical, j, stop, False, lanes)
        template, children = tile.pop("template"), tile.pop("children")
        tile.update(grid_profile=1, em=boxes.px(styles[j].get("font-size", "16px")))
        row = case(nodes[j]["line"], "reftest", template, "lane-baseline", context=tile, children=children,
                   orthogonal=mode, half_line=(784-gap)/2)
        yield (wrapper, mode), row


def compare(row, size, actual, target):
    mode = row["orthogonal"]
    match = row["reference_case"]
    if mode != match.get("orthogonal") or mode not in MODES:
        raise ValueError("different baseline writing modes")
    sideways = mode.startswith("sideways")
    frame = size[::-1] if sideways else size
    if frame[0] > row["half_line"] or frame[1] > 600:
        raise ValueError("orthogonal panel requires flex shrink or clipping")
    for query, data in ((row, actual), (match, target)):
        if any(x < 0 or y < 0 or x+w > size[0] or y+h > size[1] for x, y, w, h, *_ in ink._parts(query, data)):
            raise ValueError("overlapping orthogonal flex panels")
    # Stronger than a sampled bitmap: the same physical rotation is a
    # bijection on both the masks and the command-overlap relation.
    result = ink.exact(row, actual, target)
    return dict(result, frame=frame, expected_frame=frame,
                quarter_turns={"sideways-rl": 1, "sideways-lr": -1}.get(mode, 0))
