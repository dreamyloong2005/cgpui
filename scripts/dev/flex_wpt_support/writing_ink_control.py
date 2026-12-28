"""Place the reference's one-letter Ahem lines in its block/float rectangles."""


def _rect(frame, rgb, border=0):
    prefix = ["B", border] if border else ["R"]
    return " ".join(map(str, [*prefix, *frame, *rgb.to_bytes(3, "big")]))


def glyphs(item, frame):
    x, y, w, h = frame
    d, _ = item["stroke"]
    mode, size = item["mode"], item["em"]
    x, y, w, h = x+d, y+d, w-2*d, h-2*d
    if mode not in ("horizontal-tb", "vertical-lr", "vertical-rl", "sideways-lr", "sideways-rl"):
        raise ValueError("unsupported writing mode")
    horizontal = mode == "horizontal-tb"
    if not 0 < (w if horizontal else h) < size:
        raise ValueError("control must wrap one letter per line")
    # CSS Writing Modes: sideways-lr grows upward for LTR. The p's
    # bottom fifth rotates right instead of left in that orientation.
    for i, letter in enumerate(item["letters"]):
        span = size/5 if letter == "p" else size
        if horizontal:
            left = x+w-size if item["rtl"] else x
            yield [left, y+(i+1)*size-span, size, span]
        else:
            top = y+h-size if item["rtl"] != (mode == "sideways-lr") else y
            left = x+w-(i+1)*size if mode.endswith("-rl") else x+i*size
            if mode == "sideways-lr":
                left += size-span
            yield [left, top, span, size]


def layers(panel, frames):
    root, *rects = frames
    size, color = panel["stroke"]
    boxes, letters = [_rect(root, color, size)], []
    for item, rect in zip(panel["items"], rects, strict=True):
        size, color = item["stroke"]
        boxes += [_rect(rect, item["fill"]), _rect(rect, color, size)]
        letters.extend(_rect(bounds, 0) for bounds in glyphs(item, rect))
    return tuple(" ".join([str(len(layer)), *layer]) for layer in (boxes, letters))
