"""Observe native flow bounds, solid strokes, Ahem runs and image placement."""
from . import flows, flows_ink_source, protocol, reference, reference_pixels, square_bitmap, square_commands


def _observe(trees, brushes, raw):
    root = trees[-1]
    layout, stream = raw.split("|")
    steps, bounds = layout.split(" ", 1)
    if int(steps) != len(trees) - 1:
        raise ValueError("missing flow relayout")
    frames = protocol.rectangles(root, bounds)
    if any(min(w, h) < 0 for _, _, w, h in frames):
        raise ValueError("negative flow bounds")
    state = dict(boxes=[root])
    if len(trees) > 1:
        state.update(before=[trees[0]], during=[[s] for s in trees[1:-1]])
    image = square_bitmap.asset(state, dict(index=0, ink=brushes))
    w, h, draw = square_commands.decode(brushes, stream, image)
    if frames[0] != [0, 0, w, h]:
        raise ValueError("different flow paint and layout roots")
    if image:
        square_bitmap.verify([image], [root], [frames])
    return frames, draw, image, int(steps)


def compare(case, results):
    layouts, draws, images, backdrops, pixels = [], [], [], [], []
    cursor = 0
    for (trees, brushes, backdrop), (_, raw) in zip(flows_ink_source.scenes(case), results, strict=True):
        frames, draw, image, steps = _observe(trees, brushes, raw)
        if backdrop is not None:
            if frames[0][2:] != case["backdrop"][len(backdrops)][2:4]:
                raise ValueError("incorrect flow backdrop size")
            backdrops.append(draw)
            left, top = backdrop
        else:
            layer = case["layers"][len(layouts)]
            if layer["under"] is not None:
                host, *frames = frames
                height = frames[0][3] if layer["advance"] is None else layer["advance"]
                if host[2:] != [layer["width"], height]:
                    raise ValueError("incorrect outer flow block")
            if image:
                images.append(image)
            layouts.append(frames)
            draws.append(draw)
            left, top = layer["x"], cursor + layer["y"]
            cursor += frames[0][3] if layer["advance"] is None else layer["advance"]
        pixels.extend([x+left, y+top, w, h, rgb] for x, y, w, h, rgb in draw)
    if not layouts:
        raise ValueError("missing live flow")
    result = reference.compare(case, layouts) if case["kind"] == "reftest" else flows.compare(case, layouts)
    observed = reference_pixels.compare_ink(case, pixels)
    result["flows_ink"] = dict(observed, draws=draws, images=images, backdrop_draws=backdrops, relayout_steps=steps)
    if observed["status"] != "passed":
        result.update(status="failed", reason="native flow paint mismatch")
    return result
