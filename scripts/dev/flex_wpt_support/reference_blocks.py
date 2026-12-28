"""Reference-only block flow and fixed in-flow support boxes next to native Flex."""

# 800px viewport, default body margin 8px on each side.
BODY_WIDTH = 784


def _fixed_row(block):
    """Adjacent left floats, or an unflexed row of definite-width reference boxes."""
    s = block["style"]
    fixed = s == {"display": "flex"}
    if fixed:
        limit, edge, ink = BODY_WIDTH, 0, []
    elif s.keys() == {"border", "width", "height"}:
        edge, color = s["border"]
        limit, h = s["width"], s["height"]
        ink = [[0, 0, limit + edge * 2, edge, color],
               [0, h + edge, limit + edge * 2, edge, color],
               [0, edge, edge, h, color], [limit + edge, edge, edge, h, color]]
    else:
        raise ValueError("not a fixed horizontal reference strip")
    x = 0
    for item in block["children"]:
        v = item["style"]
        if item["children"] or not isinstance(v.get("fill"), int) or "width" not in v:
            raise ValueError("unsupported fixed reference child")
        if fixed and v.keys() == {"width", "height", "fill"}:
            height = v["height"]
        elif (not fixed and v.keys() == {"width", "height_percent", "fill", "float"} and
              v["height_percent"] == 100 and v["float"] == "left"):
            height = s["height"]
        else:
            raise ValueError("unexpected reference flow")
        ink.append([x + edge, edge, v["width"], height, v["fill"]])
        x += v["width"]
    if x > limit:
        raise ValueError("reference requires wrapping or shrinking")
    return ink


def reference_blocks(diagram):
    if diagram.refs:
        raise ValueError("chained references are not supported")
    if len(diagram.roots) == 1 and diagram.roots[0]["children"]:
        return _fixed_row(diagram.roots[0])
    y, ink = 0, []
    for block in diagram.roots:
        s = block["style"]
        positioned = {"left", "top", "position"} if "position" in s else set()
        if (block["children"] or s.keys() != {"width", "height", "fill"} | positioned or
                not isinstance(s["fill"], int)):
            raise ValueError("expected independently sized and painted reference blocks")
        ink.append([s.get("left", 0), y + s.get("top", 0), s["width"], s["height"], s["fill"]])
        y += s["height"]
    return ink


def inline_strip(nodes):
    """One final line of adjacent, equal-height, empty inline blocks."""
    x, height, ink = 0, None, []
    for node in nodes:
        s = node["style"]
        if (node["children"] or (ink and node["separator"]) or
                s.keys() != {"display", "width", "height", "fill"} or
                s["display"] != "inline-block" or not isinstance(s["fill"], int) or
                (height is not None and height != s["height"])):
            raise ValueError("unsupported inline block line")
        height = s["height"]
        ink.append([x, 0, s["width"], height, s["fill"]])
        x += s["width"]
    if x > BODY_WIDTH or not height:
        raise ValueError("unsupported inline wrapping or baseline")
    return dict(strip=ink)


def fuzzy_limits(metadata):
    if not metadata:
        return None
    if metadata.keys() != {"fuzzy"}:
        raise ValueError("unknown reftest metadata")
    (reference, limits), = metadata["fuzzy"]
    if reference is not None or len(limits) != 2:
        raise ValueError("expected just the default WPT fuzzy ranges")
    return limits
