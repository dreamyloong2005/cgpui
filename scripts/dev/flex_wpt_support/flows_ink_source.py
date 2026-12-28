"""Style the live flow trees without substituting colored boxes for bitmaps."""
from copy import deepcopy
from .position_style import SIDES


def _nodes(root):
    yield root
    for child in root.get("children", []):
        yield from _nodes(child)


def _brush(node, item):
    brush = dict(fill=item["fill"], edges={}, relative=item.get("relative", False))
    if "content" in item or item.get("blank_svg"):
        if "image_width" not in node:
            raise ValueError("missing image host")
        brush["bitmap"] = True
        if item.get("blank_svg"):
            brush.update(source="blank-svg", resource_rgb=None)
            if item["fill"] is not None:
                node["image_background"] = item["fill"]
        return brush
    if "image_width" in node:
        raise ValueError("unidentified flow bitmap")
    width, rgb = item.get("border", (0, None))
    if width and rgb is not None:
        node["border_ink"] = rgb
        brush["edges"] = {side: (width, rgb) for side in SIDES}
    if (run := item.get("ahem")) and run["ink"] is not None:
        color = run["ink"]
        node.update(glyph_r=color >> 16, glyph_g=(color >> 8) & 255, glyph_b=color & 255)
        brush["glyphs"] = [color] * run["lines"]
    brush["clip"] = node.get("scrollable_x") and node.get("scrollable_y")
    return brush


def _tree(box, layer):
    root = deepcopy(box)
    brushes = [_brush(node, ink) for node, ink in zip(_nodes(root), layer["ink"], strict=True)]
    if layer["under"] is not None:
        # The background of an auto-height block depends on its Flex child.
        width = root.pop("available_width")
        host = dict(block_host=True, width=width, available_width=width, children=[root])
        if "available_height" in root:
            host["height"] = root.pop("available_height")
        root = host
        brushes.insert(0, dict(fill=layer["under"]))
    return root, brushes


def scenes(case):
    for x, y, w, h, rgb in case["backdrop"]:
        yield [dict(block_host=True, width=w, height=h)], [dict(fill=rgb)], (x, y)
    phases = [case["before"], *case.get("during", [])] if "before" in case else []
    if any(len(s) != len(case["boxes"]) for s in phases):
        raise ValueError("different flow root counts")
    for i, (box, layer) in enumerate(zip(case["boxes"], case["layers"], strict=True)):
        trees = [_tree(state[i], layer)[0] for state in phases]
        root, brushes = _tree(box, layer)
        yield [*trees, root], brushes, None


def requests(case, request):
    lines = []
    for trees, brushes, _ in scenes(case):
        prefix = "paint observed "
        if len(trees) > 1:
            prefix += f"relayout {len(trees)-1} "
        fields = []
        for brush in brushes:
            fill = None if brush.get("bitmap") else brush["fill"]
            if fill is not None and (not isinstance(fill, int) or not 0 <= fill <= 0xffffff):
                raise ValueError("invalid flow color")
            fields.extend((fill if fill is not None else -1, 0, 2 if brush.get("relative") else 0,
                           int(bool(brush.get("clip")))))
        body = " ".join(request(t).removeprefix("layout ") for t in trees)
        lines.append(prefix + body + " " + " ".join(map(str, fields)))
    return lines
