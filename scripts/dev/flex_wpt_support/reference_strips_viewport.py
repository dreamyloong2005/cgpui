"""Secondary WPT viewport diagnostic; never replaces the strict whole-strip check."""
from .reference_strips_source import length


def flow(test, target, vertical):
    # Cyclic wrapping of floats is excluded by the joint width check in
    # origins(). The host offsets and gaps have been checked against the
    # independent block or mixed-spacer controls by the caller.
    cross = 0 if vertical else 1
    if test.origin[cross] != target.origin[cross]:
        raise ValueError("different strip cross origins")
    gaps = []
    margin = "margin-right" if vertical else "margin-bottom"
    for host in test.roots:
        s = host["style"]
        if any(k.startswith("margin") and k != margin for k in s):
            raise ValueError("unexpected strip margin")
        if "float" in s and (s["float"] != "left" or s.get("clear") != (None if vertical else "both")):
            raise ValueError("unexpected strip float")
        if vertical and "float" not in s:
            raise ValueError("expected consecutive left floats")
        gaps.append(length(s.get(margin, "0")))
    return dict(origin=test.origin, gaps=gaps, size=[800, 600], vertical=vertical)


def diagnose(flow, actual, expected):
    w, h = flow["size"]
    axis = 0 if flow.get("vertical") else 1
    source, target = list(flow["origin"]), list(flow["origin"])
    first = None
    differences, visible = [], []

    def intersects(box):
        left, top, width, height = box
        return width > 0 and height > 0 and left < w and top < h and left + width > 0 and top + height > 0

    for i, (a, b, gap) in enumerate(zip(actual, expected, flow["gaps"], strict=True), 1):
        if b[0][axis+2] is None:
            raise ValueError("need independent control advance")
        for j, (subject, ref) in enumerate(zip(a[1:], b[1:], strict=True), 1):
            block = [source[0] + subject[0], source[1] + subject[1], *subject[2:]]
            goal = [target[0] + ref[0], target[1] + ref[1], *ref[2:]]
            if block != goal:
                if not differences or differences[-1] != i:
                    differences.append(i)
                top = min(block[1], goal[1])
                first = top if first is None else min(first, top)
                if intersects(block) or intersects(goal):
                    visible.append([i, j])
        source[axis] += a[0][axis+2] + gap
        target[axis] += b[0][axis+2] + gap
    return dict(size=flow["size"], first_difference_y=first, different_panels=differences,
                visible_box_differences=visible)
