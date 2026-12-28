"""Project only authored fills, solid strokes and clip flags onto live trees."""
from . import diagram_bands


def layers(case):
    if case["kind"] == "balance":
        host = case["layer"]
        border = host["border"], 0, ("top", "right", "bottom", "left")
        yield host["colors"], border if host["border"] else None, host["clip"]
        return
    for layer in case["layers"]:
        if case["kind"] == "gap":
            yield layer["nodes"], None, False
            continue
        root = layer.get("child", layer)
        if "index" in root:
            yield root["colors"], root.get("border"), False


def palette(colors, border):
    brushes = [dict(fill=fill, edges={}) for fill in colors]
    if border:
        width, color, sides = border
        brushes[0]["edges"] = {side: (width, color) for side in sides}
    return brushes


def requests(case, request):
    snapshots = [case["before"], *case.get("during", [])] if "before" in case else []
    if any(len(s) != len(case["boxes"]) for s in snapshots):
        raise ValueError("different diagram roots during mutation")
    lines = []
    for box, (colors, border, clip) in zip(case["boxes"], layers(case), strict=True):
        root = dict(box, border_ink=border[1]) if border else box
        fields, bands = [], []
        for i, rgb in enumerate(colors):
            if isinstance(rgb, dict):
                if i or border or clip:
                    raise ValueError("requires a borderless root gradient")
                rgb, bands = diagram_bands.brush(rgb)
            if rgb is not None and (not isinstance(rgb, int) or not 0 <= rgb <= 0xffffff):
                raise ValueError("invalid diagram color")
            fields.extend([-1 if rgb is None else rgb, 0, 0, int(not i and clip)])
        prefix = "paint observed "
        if snapshots:
            prefix += f"relayout {len(snapshots)} "
        trees = [s[len(lines)] for s in snapshots] + [root]
        body = " ".join(request(t).removeprefix("layout ") for t in trees)
        lines.append(prefix + body + " " + " ".join(map(str, fields + bands)))
    return lines
