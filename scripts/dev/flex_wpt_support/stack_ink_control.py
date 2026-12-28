"""Draw the independent inline, normal list and unellipsized controls in paint order."""
from collections import defaultdict, deque
from math import ceil, floor

from . import row_ink_atlas


def masks(probes, results):
    # A positioned item can paint last even though its unpositioned probe
    # was measured first. Match by content and font weight, not paint index.
    words = defaultdict(deque)
    for node, atlas in zip(probes, results, strict=True):
        count = sum(k.startswith("text_char_") for k in node)
        text = "".join(chr(node[f"text_char_{i}"]) for i in range(count))
        words[text, 700 if node.get("label_bold") else 400].append(atlas)
    return words


def _clip(x, y, w, h):
    left, top = floor(x), floor(y)
    return [left, top, ceil(x+w)-left, ceil(y+h)-top]


def paint(commands, words):
    parts = []
    for label, x, y, w, h, color, *extra in commands:
        if label == "-" or label.startswith("#"):
            parts.append("R " + " ".join(map(str, [x, y, w, h, *color.to_bytes(3, "big")])))
            if label.startswith("#"):
                parts.append(f"B {int(label[1:])} {x} {y} {w} {h} 0 0 0")
            continue
        masks = words[label, extra[-1] if extra else 400]
        if not masks:
            raise ValueError("missing isolated stack word")
        prefix = "C " + " ".join(map(str, _clip(*extra[:4]))) + " " if extra else ""
        parts.append(prefix + row_ink_atlas.word(masks.popleft(), label, x, y, color))
    return " ".join([str(len(parts)), *parts])
