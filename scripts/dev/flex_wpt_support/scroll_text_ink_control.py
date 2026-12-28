"""Only block reference dimensions, fixed width probes and isolated font masks enter these planes."""
from .row_ink_atlas import word


def compose(kind, control, items, frames, probes):
    if kind == "scroll-zero-width":
        square, = items
        control.fill(frames, square["fill"])
    elif kind == "scroll-shrink-fixed":
        root, *labels = items
        control.fill(frames[0], root["fill"])
        for label, (x, y, _, _) in zip(labels, frames[2::2], strict=True):
            control.glyph(word(next(probes, ""), label["text"], x, y), None)
    elif kind == "scroll-fixed-controls":
        root, container, leaf = items
        if container["fill"] >= 0:
            raise ValueError("unexpected scrollbar backing")
        control.fill(frames[0], root["fill"])
        clip = list(map(float, frames[2]))
        control.fill(frames[2], leaf["fill"])
        control.glyph(word(next(probes, ""), leaf["text"], *clip[:2]), clip)
    else:
        raise ValueError("unknown scroll text reference")
