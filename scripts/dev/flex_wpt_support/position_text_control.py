"""Place isolated masks from the independent reference markup and intrinsic metrics."""
from . import self_ink_stream, self_ink_text
from .position_style import edges


def _atomic(case, probes):
    css, children = case["expected"]
    if css["justify-content"] != "space-around" or not children:
        raise ValueError("unsupported label distribution")
    # This control has a zero-margin body and one unbroken word per item.
    line, occupied, sizes = 0, 0, []
    for (text, style), atlas in zip(children, probes, strict=True):
        if len(text.split()) != 1:
            raise ValueError("unsupported wrapping label")
        _, w, h, _ = atlas.split(maxsplit=3)
        w, h = float(w), float(h)
        margin = edges(style, "margin")
        horizontal = w + margin["margin_left"] + margin["margin_right"]
        line = max(line, h + margin["margin_top"] + margin["margin_bottom"])
        occupied += horizontal
        sizes.append((horizontal, margin, w))
    gap = (800-occupied)/len(children)
    if gap < 0:
        raise ValueError("negative free space in reference strip")
    frames, x = [[0, 0, 800, line]], gap/2
    for width, m, w in sizes:
        y = m["margin_top"]
        frames.append([x+m["margin_left"], y, w, line-y-m["margin_bottom"]])
        x += width + gap
    return frames


def paint(case, probes):
    cells = case["position_controls"]
    if case["comparison"] == "legacy-vertical-label":
        text = case["expected"]
        root, label = cells
        if label["text"] != text:
            raise ValueError("different vertical label")
        # One unconstrained vertical line: natural line height sets its width.
        lines = list(self_ink_text._lines(text, 2048, iter(probes)))
        (line, advance), = lines
        width = max(h for _, _, h, _ in line)
        frames = [[0, 0, width, advance]]*2
        cells = [root, dict(label, style={"writing-mode": "vertical-rl"})]
    else:
        frames = _atomic(case, probes)
    masks, items, words = iter(probes), [], []
    for index, (cell, frame) in enumerate(zip(cells, frames, strict=True)):
        items.append(dict(cell, index=index))
        if cell.get("text"):
            label = dict(style={}, widths=[0]*4) | cell
            words.extend(self_ink_text.labels(label, frame, masks, None))
    if next(masks, None) is not None:
        raise ValueError("unused positioning word probe")
    return frames, self_ink_stream.reference(items, frames, words, 0, 0)
