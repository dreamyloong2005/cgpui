"""Keep CSS colors independent from validated image resource pixels."""
import re
from .geometry_boxes import EDGES, pixels
from .square_raster import gradient


def color(raw):
    if raw in (None, "rgba(0, 0, 0, 0)"):
        return None
    m = re.fullmatch(r"rgb\((\d+), (\d+), (\d+)\)", raw)
    if not m or max(map(int, m.groups())) > 255:
        raise ValueError(f"non-opaque color {raw}")
    return int.from_bytes(bytes(map(int, m.groups())), "big")


def _paint(s, image):
    if s.get("opacity") == "0" and image is not None:
        return dict(fill=None, edges={}, image=True)
    if s.keys() & {"opacity", "outline-style", "visibility", "background-clip", "box-shadow"}:
        raise ValueError("complex paint layer")
    edges = {}
    for side in EDGES:
        key = "border-" + side
        if key + "-width" not in s:
            continue
        if s.get(key + "-style") != "solid":
            raise ValueError("non-solid border")
        edges[side] = (pixels(s[key + "-width"]), color(s.get(key + "-color", "rgb(0, 0, 0)")))
    if image is not None and (any(c is None for _, c in edges.values()) or
                              any(k.startswith("padding-") and k != "padding-left" for k in s)):
        raise ValueError("image content clipping")
    return dict(fill=image if image is not None else color(s.get("background-color")), edges=edges,
                image=image is not None)


def decorate(box, style, image):
    ink = _paint(style, image)
    colors = {rgb for _, rgb in ink["edges"].values()}
    if len(colors) == 1 and None not in colors:
        box["border_ink"] = colors.pop()
    if image is not None and ink["fill"] is not None:
        ink["bitmap"] = True
        background = color(style.get("background-color"))
        if background is not None:
            box["image_background"] = background
    if "background-image" in style:
        if ink["image"] or ink["edges"]:
            raise ValueError("decorated gradient")
        ink["gradient"] = gradient(style["background-image"], color)
    return ink
