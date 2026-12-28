"""Collect control brushes directly from the block or fixed-position reference."""
from .scroll_text_ink_source import items


def attach(case, test, ref):
    kind = case["comparison"]
    groups, targets = [], []
    if kind == "scroll-fixed-controls":
        for i, _ in enumerate(case["scroll_gutters"]):
            j = i % len(test.roots)
            groups.append([[i, list(items(test.roots[j]))]])
            targets.append(list(items(ref.roots[j])))
    elif kind == "scroll-shrink-fixed":
        root, = test.roots
        wrapper, child, *tail = items(root)
        if child != {"fill": -1}:
            raise ValueError("unexpected fixed inner brush")
        groups.append([[0, [wrapper, *tail]]])
        targets.append(list(items(ref.roots[0])))
    elif kind == "scroll-clipped-labels":
        groups.append([[0, list(items(test.roots[0]))], [1, list(items(ref.roots[0]))]])
        targets.append(list(items(ref.roots[0])))
    elif kind == "scroll-zero-width":
        groups.append([[i, list(items(node))] for i, node in enumerate(test.roots)])
        targets.append(list(items(ref.roots[0])))
    else:
        raise ValueError("unknown scroll label panel")
    case.update(surface=dict(scroll_text=groups), scroll_text_controls=targets)
