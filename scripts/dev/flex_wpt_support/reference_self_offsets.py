"""Baseline of the independent reference line, before its top and bottom edges."""
from .position_style import px


def frames(plan, probes):
    edge, room = plan["edge"], plan["available"]
    x, top, bottom = edge, 0, 0
    atoms = []
    for cell in plan["cells"]:
        first, w, natural = next(probes)
        if not first:
            raise ValueError("missing line measurement")
        css = cell["style"]
        mt = px(css.get("margin-top", "0"))
        # Inline tables expose the first row, inline blocks the final line.
        offset = first
        if cell["display"] == "inline-block":
            offset += natural / cell["lines"] * (cell["lines"]-1)
        height = px(css["height"]) if "height" in css else natural
        top = max(top, mt + offset)
        bottom = max(bottom, height - offset)
        atoms.append([x, -offset, w, height])
        x += w
    if x + edge > room:
        raise ValueError("reference would wrap")
    return [[0, 0, room, 2*edge + top + bottom],
            *[[x, y + top + edge, w, h] for x, y, w, h in atoms]]
