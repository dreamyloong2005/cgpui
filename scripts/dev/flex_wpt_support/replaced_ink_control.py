"""Independent inline and float controls. Pattern borders after snapping shared edges."""
from math import floor, isfinite

from .panel_surface import sides


def snap(rect):
    x, y, w, h = rect
    if not all(isfinite(n) and abs(n) <= 2048 for n in rect) or min(w, h) <= 0:
        raise ValueError("invalid replaced rectangle")
    left, top, right, bottom = (floor(v+.5) for v in (x, y, x+w, y+h))
    return [left, top, right-left, bottom-top]


def rectangles(panel, expected):
    frames = panel.get("fixed", expected)
    if panel.get("clip"):
        # The reference's overflow clip is the padding box. The fixtures
        # have no padding, and the fixed child starts at the inner corner.
        _, item, child = frames
        edge = panel["items"][1]["edge"][0]
        if child[:2] != [item[0]+edge, item[1]+edge]:
            raise ValueError("unsupported minimum item origin")
        frames = [*frames[:2], [*child[:2], min(child[2], item[2]-2*edge), min(child[3], item[3]-2*edge)]]
    for frame, brush in zip(frames, panel["items"], strict=True):
        if "label" in brush:
            if frame != [0, 0, None, None]:
                raise ValueError("unexpected anonymous label anchor")
            continue
        edge, image, fill = brush["edge"], brush.get("resource"), brush["fill"]
        if not edge and not image and fill is None:
            # The block/float control omits the transparent flex container.
            continue
        box = snap(frame)
        if fill is not None:
            yield box + [fill]
        inset = 0
        if edge:
            inset, kind, color = edge
            yield from sides(box, [inset]*4, color, kind)
        if image and image["rgb"] is not None:
            x, y, w, h = box
            yield [x+inset, y+inset, w-2*inset, h-2*inset, image["rgb"]]
