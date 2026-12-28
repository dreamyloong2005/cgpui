"""Serialize authored brushes and only the raw label or radial inputs."""
import re

from . import scroll_fixed_ink_source
from .flow_overflow_boxes import border
from .panel_colors import color
from .position_style import SIDES
from .self_ink_source import _nodes, _word


def items(root):
    css = root["style"]
    width, stroke = border(css)
    edges = {s: [width, color(stroke)] for s in SIDES} if width and stroke != "transparent" else {}
    name = css.get("background")
    item = dict(edges=edges, clip=css.get("overflow", "visible") != "visible",
                forced=css.get("overflow") == "scroll")
    if name and name.startswith("radial-"):
        match = re.fullmatch(r"radial-gradient\(at right (\d+)%, (\w+), (\w+), (\w+)\)", name)
        if not match or not 0 < int(match[1]) < 100:
            raise ValueError("unknown radial brush")
        stops = list(map(color, match.groups()[1:]))
        item.update(fill=stops[0], radial=[int(match[1]), *stops])
    else:
        item["fill"] = 0xcccccc if name == "#CCC" else color(name) if name else None
    if root.get("text"):
        item.update(text=root["text"], style=css, widths=[0]*4)
    yield item
    for child in root["children"]:
        yield from items(child)


def requests(case, request):
    panels = case["surface"]["overflow"]
    lines, probes = [], []
    for box, paints in zip(case["boxes"], panels, strict=True):
        tree = scroll_fixed_ink_source.styled(box, paints)
        labels = [i for i in paints if "text" in i]
        radial = paints[-1].get("radial")
        if not labels and not radial:
            scene = dict(boxes=[box], surface=dict(scroll_fixed=[paints]))
            lines.extend(scroll_fixed_ink_source.requests(scene, request))
            continue
        for node, paint in zip(_nodes(tree), paints, strict=True):
            if paint["fill"] is not None:
                node["image_background"] = paint["fill"]
            if "text" in paint:
                probes.append(_word(node, paint["text"], request))
        mode = "radial " + " ".join(map(str, radial)) if radial else "labels"
        lines.append("panel overflow " + request(tree).removeprefix("layout ") + " " + mode)
    return lines + probes
