"""Compare visible item frames or unwrapped label origins and decorated blocks."""
from .reference_gutter_lines import frame
from . import reference_text_wrap_controls


def _block(plan, probes):
    style = plan["style"]
    edge, (w, h) = frame(style)
    lines, y = [], edge
    for _ in range(plan["count"]):
        (x, top, width, height), = next(probes)
        if x or top or min(width, height) <= 0:
            raise ValueError("invalid isolated label")
        lines.append([edge, y, width, height])
        y += height
    if w is None:
        w = max(line[2] for line in lines) if style.get("float") == "left" else plan["available"] - 2*edge
    h = h if h is not None else y-edge
    if plan["compare_extent"]:
        for line in lines:
            if line[2] > w:
                raise ValueError("reference would wrap")
            line[2] = w
    return [[0, 0, w+2*edge, h+2*edge], *lines]


def compare(case, results):
    n = len(case["expected"])
    probes = iter(results[n:])
    controls, errors = [], []
    for plan, frames in zip(case["expected"], results[:n], strict=True):
        if plan["side"] in ("right", "solid"):
            goal, actual = reference_text_wrap_controls.check(plan, frames, probes)
        elif plan["side"] == "order":
            actual, x, goal = frames[1 if plan["flex"] else 2:], 0, []
            for word in plan["target"]:
                (_, _, w, h), = next(probes)
                if min(w, h) <= 0:
                    raise ValueError("empty control run")
                goal.append([x, 0, w, h])
                x += w
            actual = sorted(actual, key=lambda r: r[0])
            if [word for r, word in sorted(zip(frames[-len(actual):], plan["words"], strict=True))] != plan["target"]:
                raise ValueError("different inline order")
        elif plan["side"] == "collapsed":
            target = next(probes)
            goal = [target[0], *(target[i] for i in plan["target"])]
            actual = [frames[0], *(frames[i] for i in plan["visible"])]
            for group, visible in [(frames, plan["visible"]), (target, plan["target"])]:
                if any(r[2] for i, r in enumerate(group) if i and i not in visible):
                    raise ValueError("hidden label still contributes inline space")
        else:
            goal = _block(plan, probes)
            # The reference block and flex child can stretch differently.
            # Neither has fill, borders or clipping; compare the placement
            # of identical single-line text and all four outer edges.
            actual = frames
            if not plan["compare_extent"]:
                if any(min(r[2:]) <= 0 for r in frames[1:]):
                    raise ValueError("empty flex label")
                actual = [frames[0], *(r[:2] for r in frames[1:])]
                goal = [goal[0], *(r[:2] for r in goal[1:])]
        controls.append(goal)
        errors.extend(abs(x-y) for a, b in zip(actual, goal, strict=True) for x, y in zip(a, b, strict=True))
    if next(probes, None) is not None:
        raise ValueError("unconsumed text probes")
    peak = max(errors)
    return dict(status="passed" if peak <= .001 else "failed", actual=results[:n],
                control=controls, probes=results[n:], max_difference=peak)
