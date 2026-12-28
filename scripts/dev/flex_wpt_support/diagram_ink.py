"""Check native color planes as well as the original geometry-based raster."""
from . import balance, balance_boxes, diagram_bands, diagram_source, gap, gap_blocks, protocol, reference_pixels, square_commands


def compare(case, results):
    frames, draws, bands = [], [], []
    steps = 1 + len(case.get("during", [])) if "before" in case else 0
    for box, style, (_, raw) in zip(case["boxes"], diagram_source.layers(case), results, strict=True):
        layout, stream = raw.split("|")
        count, bounds = layout.split(" ", 1)
        if int(count) != steps:
            raise ValueError("missing live diagram relayout")
        frames.append(protocol.rectangles(box, bounds))
        colors, border, _ = style
        backdrop = []
        if isinstance(colors[0], dict):
            diagram_bands.brush(colors[0])
            backdrop = list(reference_pixels.background(*frames[-1][0], colors[0]))
            colors = [r[4] for r in backdrop] + colors[1:]
        width, height, draw = square_commands.decode(diagram_source.palette(colors, border), stream)
        if draw[:len(backdrop)] != backdrop:
            raise ValueError("painted gradient does not match the original stops")
        bands.append(len(backdrop))
        if frames[-1][0] != [0, 0, width, height]:
            raise ValueError("different painted and laid-out roots")
        draws.append(draw)
    if case["kind"] == "balance":
        result = balance.compare(case, frames)
        ink = balance_boxes.paint(case["layer"], frames[0], draws[0])
    elif case["kind"] == "gap":
        result = gap.compare(case, frames)
        ink = gap_blocks.paint(case, frames, draws)
    elif case["kind"] == "reftest":
        result = reference_pixels.compare(case, frames)
        ink = reference_pixels.compose(case, frames, draws)
    else:
        raise ValueError("invalid color diagram")
    observed = (gap.compare_colors(ink, case["expected"]) if case["kind"] == "gap"
                else reference_pixels.compare_ink(case, ink))
    result["diagram_ink"] = dict(observed, relayout_steps=steps, draws=draws)
    if any(bands):
        result["diagram_ink"]["host_bands"] = bands
    if observed["status"] != "passed":
        result.update(status="failed", reason="native diagram paint mismatch")
    return result
