"""Read each host's own CSS box brushes, inline runs and empty canvas resources."""
import re

from .figure_ink_source import nodes
from .position_style import PALETTE, px

_COLORS = PALETTE | {"brown": 0xa52a2a}


def brushes(root):
    items = []
    for node in nodes(root):
        css = node["style"]
        paint = dict(fill=_COLORS[css.get("background", "transparent")], edge=0)
        if "border" in css:
            width, kind, color = css["border"].split()
            if kind != "solid" or px(width) <= 0:
                raise ValueError("unsupported content border")
            paint.update(edge=px(width), stroke=_COLORS[color])
        if text := node.get("text"):
            size, family = css["font"].split()
            # Each admitted word is one solid em; space contributes only advance.
            if family != "Ahem" or "padding" in css or not re.fullmatch(r"[abc](?: [abc])*", text):
                raise ValueError("unsupported content text")
            paint.update(text=text, em=px(size), ink=0)
        if bitmap := node.get("bitmap"):
            if node["tag"] != "canvas" or node["children"] or "padding" in css:
                raise ValueError("unsupported content resource")
            size = [bitmap["image_width"], bitmap["image_height"]]
            paint["resource"] = dict(source="canvas", size=size, rgb=None)
        items.append(paint)
    return dict(items=items)
