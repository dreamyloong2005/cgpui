"""Require both original form geometry and two independently painted controls."""
from . import forms_ink_fieldset as group, forms_ink_parts as parts, forms_ink_render as render, protocol


def _record(subject, control):
    (a, source), (b, target) = subject, control
    roles = source["widgets"], target["widgets"]
    if roles[0] != roles[1] and roles != (["fieldset"], ["scroll-box"]):
        raise ValueError("unmatched form roles")
    return dict(subject=source, control=target, actual_sha256=source["sha256"],
                control_sha256=target["sha256"], match=a == b)


def _page(trees, panel, raw):
    *boxes, commands = raw.split("|")
    frames = [protocol.rectangles(t, r) for t, r in zip(trees, boxes, strict=True)]
    roles, commands = commands.split(";")
    if roles.split() != panel["widgets"]:
        raise ValueError("wrong native form controls")
    paint = render.stream(panel, commands)
    parts.verify(frames, panel, paint[1])
    return frames, paint


def _indicators(case, results, compare_boxes):
    n = len(case["boxes"])
    frames, records = [], []
    for tree, source, target, (_, a), (_, b) in zip(case["boxes"], case["surface"]["forms"],
            case["forms_controls"], results[:n], results[n:], strict=True):
        layout, live = a.split("|")
        reference, fixed = b.split("|")
        frames.append(protocol.rectangles(tree, layout))
        box, = protocol.rectangles(target["block"], reference)
        records.append(_record(render.toggle(source, frames[-1][-1], live), render.toggle(target, box, fixed)))
    return compare_boxes(case, frames), records


def _layout(trees, results):
    return [protocol.rectangles(tree, raw) for tree, (_, raw) in zip(trees, results, strict=True)]


def _pair(case, results, compare_boxes):
    source, = case["surface"]["forms"]
    target, = case["forms_controls"]
    kind, trees = case["comparison"], case["boxes"]
    if kind == "form-overflow":
        (_, raw), = results
        return group.overflow(case, raw, compare_boxes)
    if kind == "form-fieldset-line":
        frames, test = _page(trees[:1], source, results[0][1])
        probes = _layout(trees[1:], results[1:len(trees)])
        result = compare_boxes(case, frames + probes)
        return result, test, group.line(case, target, result, probes, results[len(trees):])
    n = len(trees)//2
    if kind == "form-range":
        first, control = results[:n], results[n:]
        a, test = _page(trees[:1], source, first[0][1])
        b, ref = _page(trees[n:n+1], target, control[0][1])
        a += _layout(trees[1:n], first[1:])
        b += _layout(trees[n+1:], control[1:])
        parts.slider(a, test[1])
        parts.slider(b, ref[1])
    else:
        (_, first), (_, control) = results
        a, test = _page(trees[:n], source, first)
        b, ref = _page(trees[n:], target, control)
    return compare_boxes(case, a+b), test, ref


def compare(case, results, compare_boxes):
    if case["comparison"] == "form-toggles":
        result, panels = _indicators(case, results, compare_boxes)
    else:
        result, test, ref = _pair(case, results, compare_boxes)
        panels = [_record(test, ref)]
    result["forms_ink"] = panels
    if not panels or not all(p["match"] for p in panels):
        result.update(status="failed", reason="different form control rendering")
    return result
