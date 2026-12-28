"""Prepare the input-only style stream for native PaintList observations."""
from . import square_bitmap, square_gradient_source, square_observed
from .square_commands import decode


def prepare(case):
    layers = [layer for layer in case["layers"] if "index" in layer]
    if mode := square_observed.mode(case, layers):
        case.update(kind="paint", comparison=mode)
        return
    # A stacking order cannot affect a layer with a single visible box.
    required = False
    for layer in layers:
        ink = layer["ink"]
        if sum(bool(i["edges"] or i.get("gradient") or i["fill"] is not None) for i in ink) > 1:
            required |= any(i.get("stack") and (i.get("z") or not i.get("positioned") or j+1 != len(ink))
                            for j, i in enumerate(ink))
    glyphs = any(i.get("glyphs") for layer in layers for i in layer["ink"])
    unsupported = "before" in case and not glyphs or any(i["edges"] or i.get("image") or i.get("gradient")
                                          for layer in layers for i in layer["ink"])
    if unsupported:
        if required:
            raise ValueError("stacking requires a supported native paint stream")
        return
    case.update(kind="paint", comparison="native-paint-list-rgb")


def requests(case, request):
    layers = [layer for layer in case["layers"] if "index" in layer]
    lines = []
    for box, layer in zip(case["boxes"], layers, strict=True):
        fields = []
        brushes, band = layer["ink"], []
        if case.get("comparison") == square_gradient_source.MODE:
            box, brushes, band = square_gradient_source.scene(box, brushes)
        for item in brushes:
            rgb = None if item.get("bitmap") else item["fill"]
            if rgb is not None and (not isinstance(rgb, int) or not 0 <= rgb <= 0xffffff):
                raise ValueError("invalid paint color")
            fields.extend((rgb if rgb is not None else -1, item.get("z", 0),
                           2 if item.get("relative") else int(item.get("positioned", False)),
                           int(item.get("clip", False))))
        trees = [box]
        if "before" in case:
            trees = [case["before"][len(lines)], *(s[len(lines)] for s in case.get("during", [])), box]
        mode = case.get("comparison")
        prefix = "paint "
        if mode in square_observed.MODES:
            prefix += "image " if mode == square_bitmap.MODE else "observed "
        if len(trees) > 1:
            prefix += f"relayout {len(trees)-1} "
        lines.append(prefix + " ".join(request(b).removeprefix("layout ") for b in trees) +
                     " " + " ".join(map(str, fields + band)))
    return lines
