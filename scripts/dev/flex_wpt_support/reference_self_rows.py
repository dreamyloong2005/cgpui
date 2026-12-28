"""Unwrapped, independently positioned floats and inline-block baseline pairs."""
from .position_style import px
from .reference_alignment_source import EDGES, FONT, extent, geometry


def flatten(outer):
    for child in outer["children"]:
        css = child["style"]
        if child["children"]:
            if css.get("float") != "left" or len(child["children"]) != 2:
                raise ValueError("unexpected float wrapper")
            for cell in child["children"]:
                if cell["style"].get("display") != "inline-block":
                    raise ValueError("not an inline baseline pair")
                yield cell, "baseline", css
        elif css.get("float") == "left" or outer["style"].get("display") == "flex":
            yield child, "fixed", {}
        else:
            raise ValueError("unexpected reference row")


def compatible(css, host):
    keys = {"align-items", "align-self", "width", "display"}
    return (css.get("display") in ("flex", "inline-flex") and
            host.get("display") in (None, "flex", "inline-block") and
            not host.keys() - EDGES - FONT - {"vertical-align", "display"} and
            {k: v for k, v in css.items() if k not in keys} == {k: v for k, v in host.items() if k not in keys})


def frames(plan, probes):
    root = geometry(plan["host"], False)
    x, y = extent(root, "left"), extent(root, "top")
    result, baseline, offsets = [], 0, []
    for css, mode, wrapper in plan["rows"]:
        if (css.keys() - EDGES - FONT - {"float", "position", "top", "display", "background",
                                         "writing-mode", "direction"} or
                css.get("position") not in (None, "relative")):
            raise ValueError("unknown reference placement")
        box = geometry({k: v for k, v in css.items() if k in EDGES})
        distance, text_width, intrinsic_height = next(probes)
        height = intrinsic_height
        top = box["margin_top"] + px(css.get("top", "0"))
        w = box["width"] + extent(box, "left") + extent(box, "right")
        if "height_percent" in box:
            if box["height_percent"] != 100:
                raise ValueError("unknown reference percentage")
            height = root["height"]
        h = box.get("height", height) + extent(box, "top") + extent(box, "bottom")
        if mode == "baseline":
            if not distance:
                raise ValueError("missing inline-block baseline")
            base = top + extent(box, "top") + distance
            baseline = max(baseline, base)
            offsets.append((len(result), base))
        result.append([x + box["margin_left"], y + top, w, h])
        if plan["table"]:
            # The CSS table has a single anonymous borderless cell.
            result.extend([result[-1].copy(), [x, y + top, text_width, intrinsic_height]])
        x += box["margin_left"] + w + box["margin_right"]
    for index, base in offsets:
        for i in range(index, index + (3 if plan["table"] else 1)):
            result[i][1] += baseline - base
    if "width" in root and root["width"] != x - extent(root, "left"):
        raise ValueError("expected a full row")
    return [[0, 0, x + extent(root, "right"), root["height"] + y + extent(root, "bottom")], *result]
