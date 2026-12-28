"""Adjacent equal-color spacers vs one continuous reference rectangle."""
from .reference_strips_source import geometry, length


def _rect(node, subject):
    s = node["style"]
    if node["children"] or s.keys() - {"width", "height", "background", "display", "border"}:
        raise ValueError("unexpected spacer content")
    if (s.get("border", "0") != "0" or s.get("display", "block") not in ("inline-block", "block")
            or (not subject and s.get("display"))):
        raise ValueError("unexpected spacer decoration")
    return length(s["width"]), length(s["height"]), s["background"]


def flatten(host, vertical):
    """Resolve only controls with a single fixed block and shrink-to-fit wrapper."""
    nested = {}
    tiles = []
    for item in host["children"]:
        if item["children"]:
            rect, = item["children"]
            w, h, fill = _rect(rect, False)
            s = item["style"]
            if s.keys() - {"display", "width", "height", "background", "border"}:
                raise ValueError("unexpected spacer wrapper style")
            if s["background"] in nested:
                raise ValueError("ambiguous spacer wrapper")
            nested[s["background"]] = (w, h, fill)
            axis = "height" if vertical else "width"
            if axis in s:
                raise ValueError("fixed main size for nested control")
            item = dict(item, children=[], style={**s, axis: f"{h if vertical else w}px"})
        tiles.append(item)
    return dict(host, children=tiles), nested


def expand(host, boxes, frames, nested):
    """Compare the entire colored region, including all native descendants."""
    result = [frames[0]]
    for item, box, frame in zip(host["children"], boxes, frames[1:], strict=True):
        result.append(frame)
        if not item["children"]:
            continue
        x, y, width, height = frame
        w, h, fill = nested.pop(item["style"]["background"])
        count = len(item["children"])
        if (width != w and height != h) or w > width or h > height or w == h and count > 1:
            raise ValueError("unexpected spacer aspect")
        inline = w >= h
        dx, dy = (w / count, 0) if inline else (0, h / count)
        for i, node in enumerate(item["children"]):
            if _rect(node, True) != (dx or w, dy or h, fill):
                raise ValueError("unequal spacer tiles")
            child, _, _ = geometry(node)
            if node["style"].get("display") == "inline-block":
                child["inline_block"] = True
            box.setdefault("children", []).append(child)
            result.append([x + i * dx, y + i * dy, dx or w, dy or h])
    if nested:
        raise ValueError("unmatched spacer")
    return result
