"""Decorate floated collapse panels and position each row after clearance."""
from .position_style import SIDES, edges
from .reference_pixels import WIDTH
from .reference_strips_source import geometry


def brushes(host):
    # Keep the subject's collapsed fills: accidentally painting a hidden
    # item must still leave ink. Only explicit control struts have no box.
    _, shell, _ = geometry(dict(style={k: host["style"][k] for k in ("border", "background")}), root=True)
    return [shell, *((item["style"].get("background"), {}) for item in host["children"])]


def layers(host, frames):
    return [[box, brush] for box, brush in zip(frames, brushes(host), strict=True) if box[2] and box[3]]


def margin(style):
    values = edges(style, "margin")
    result = [values["margin_" + side] for side in SIDES]
    if min(result) < 0:
        raise ValueError("overlapping float margins")
    return result


def origins(flow, frames):
    x, y = flow["origin"]
    bottom = y
    for i, (panel, outside) in enumerate(zip(frames, flow["margins"], strict=True)):
        if i in flow["clear"]:
            x, y = flow["origin"][0], bottom
        t, r, b, l = outside
        w, h = panel[0][2:]
        if x + l + w + r > WIDTH - 8:
            raise ValueError("unmodeled wrapping of collapse floats")
        yield x + l, y + t
        x += l + w + r
        bottom = max(bottom, y + t + h + b)
