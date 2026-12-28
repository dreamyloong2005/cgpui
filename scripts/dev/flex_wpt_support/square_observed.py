"""Compare both native draws and geometry for the same live Flex subtree."""
from . import square_bitmap, square_gradient, square_gradient_source
from .protocol import rectangles

RELAYOUT = "native-relayout-paint-list-rgb"
BORDER = "native-border-paint-list-rgb"
MODES = {RELAYOUT, BORDER, square_bitmap.MODE, square_gradient_source.MODE}


def mode(case, layers):
    items = [item for layer in layers for item in layer["ink"]]
    if square_gradient.supported(case, layers, items):
        return square_gradient_source.MODE
    if any(i.get("gradient") or i.get("glyphs") or i.get("word") or
           len({rgb for _, rgb in i["edges"].values()}) > 1 for i in items):
        return None
    images = [i for i in items if i.get("image")]
    if images:
        return square_bitmap.MODE if len(images) == 1 and images[0].get("bitmap") else None
    if any(i["edges"] for i in items):
        return BORDER
    if "before" in case and any(i["fill"] is not None for i in items):
        return RELAYOUT
    return None


def compare(case, results, compose):
    layers = [layer for layer in case["layers"] if "index" in layer]
    if mode(case, layers) != case["comparison"]:
        raise ValueError("unverified observed composition")
    image = case["comparison"] == square_bitmap.MODE
    frames, draws, assets = [], [], []
    for box, layer, raw in zip(case["boxes"], layers, results, strict=True):
        if layer["index"] != len(frames):
            raise ValueError("unordered observed layers")
        bounds, paint = raw.split("|")
        if not image:
            steps, bounds = bounds.split(" ", 1)
            if int(steps) != (1 + len(case.get("during", [])) if "before" in case else 0):
                raise ValueError("incomplete native relayout")
        frames.append(rectangles(box, bounds))
        draws.append(paint)
        if image:
            assets.append(square_bitmap.asset(case, layer))
    # Keep the original reference-vs-layout check as an additional hard gate.
    layout = compose(dict(case, kind="square"), frames)
    if case["comparison"] == square_gradient_source.MODE:
        result = square_gradient.compare(case, layers[0]["ink"], frames[0], draws[0])
    else:
        result = compose(case, draws, assets)
    result.update(layout_ink=layout)
    if image:
        result["image_draw"] = square_bitmap.verify(assets, case["boxes"], frames)
    elif "before" in case:
        result["relayout_steps"] = int(steps)
    if layout["status"] != "passed" and result["status"] == "passed":
        result.update(status=layout["status"], reason="observed layout does not match the reference")
    return result
