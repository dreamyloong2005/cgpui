"""Associate one verified resource with the final native image element."""
from . import square_transparency

MODE = "native-image-paint-list-rgb"


def _nodes(box):
    yield box
    for child in box.get("children", []):
        yield from _nodes(child)


def asset(case, layer):
    index = layer["index"]
    boxes = list(_nodes(case["boxes"][index]))
    pos = [j for j, b in enumerate(boxes) if "image_width" in b]
    if pos != [j for j, ink in enumerate(layer["ink"]) if ink.get("bitmap")]:
        raise ValueError("bitmap not associated with an image element")
    if not pos:
        return None
    j, = pos
    box = boxes[j]
    size = [box["image_width"], box["image_height"]]
    asset_id = 1
    if "before" in case:
        for snapshot in [case["before"], *case.get("during", [])]:
            prior = list(_nodes(snapshot[index]))[j]
            if any(prior.get(k) != box.get(k) for k in ("image_background", "border_ink", "image_opacity")):
                raise ValueError("unsupported image decoration mutation")
            if [prior.get("image_width"), prior.get("image_height")] != size:
                asset_id = 2
    ink = layer["ink"][j]
    rgb = ink.get("resource_rgb", ink["fill"])
    source = ink.get("source", "opaque")
    if (source in square_transparency.CLEAR) != (rgb is None):
        raise ValueError("unverified bitmap alpha")
    return dict(id=asset_id, size=size, rgb=rgb, source=source, background=box.get("image_background"),
                opacity=box.get("image_opacity", 1))


def verify(assets, boxes, frames):
    for draw, root, layer in zip(assets, boxes, frames, strict=True):
        if draw:
            j, = [i for i, n in enumerate(_nodes(root)) if "image_width" in n]
            square_transparency.verify(draw, list(_nodes(root))[j], layer[j])
            return draw
    raise ValueError("no image draw in observed layers")
