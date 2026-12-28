"""Compare adjacent native Grid panels, including layout advances and baselines."""
import math
import re

from . import backdrop, diagram, float_diagrams, inline_panels, panel_groups, positioned_panels
from . import captioned_blocks, protocol, reference, stacked_diagrams, wrapped_diagrams
from . import panel_reference
from .reftest_header import caption

GRIDS = ("grid", "inline-grid")


def _parts(nodes, css, first):
    indices = [j for j in range(first, len(nodes)) if nodes[j]["parent"] == -1]
    if not indices or indices[0] != first or len(indices) > 256:
        raise ValueError("invalid panel count")
    for i, end in zip(indices, [*indices[1:], len(nodes)], strict=True):
        tree = backdrop._slice(nodes, i, end, 0)
        root = dict(css[i])
        if (tree[0]["tag"] != "div" or root.keys() & {"float", "clear", "writing-mode", "direction", *reference.SIDES}
                or root.get("position") not in (None, "relative") or
                any(n["text"].strip(reference.SPACE) or "image" in n for n in tree)):
            raise ValueError("unsupported panel formatting context")
        margin = [reference.length(root.pop("margin-"+d, "0px")) for d in reference.SIDES]
        if not all(v >= 0 and v.is_integer() for v in margin):
            raise ValueError("negative or fractional panel margin")
        yield tree, [root, *css[i+1:end]], margin


def _grid(nodes, styles, margin, flush):
    root = dict(styles[0])
    hidden = root.get("overflow-x") == root.get("overflow-y") == "hidden"
    if hidden:
        if root.get("display") != "grid" or root.keys() & reference.BORDER:
            raise ValueError("unexpected hidden panel")
        del root["overflow-x"], root["overflow-y"]
    if (margin[1] or margin[3]) and "width" not in root:
        raise ValueError("missing margined panel width")
    result = diagram.request(nodes, [root, *styles[1:]], 0, flush=flush)
    if hidden:
        result["context"]["hidden"] = True
    result["property"] = "grid-panel"
    return result


def _pair(test, styles, first, ref, css, other, name, flush):
    checks = []
    pairs = zip(_parts(test, styles, first), _parts(ref, css, other), strict=True)
    for (tree, group, margins), (target, match, spaces) in pairs:
        if margins != spaces or group[0].get("display") not in GRIDS:
            raise ValueError("mixed panel contexts or margins")
        row = _grid(tree, group, margins, flush)
        row.update(reference=name, panel_index=len(checks), panel_margins=margins)
        inline = group[0]["display"] == "inline-grid"
        if match[0].get("display") in GRIDS:
            if (group[0]["display"] != match[0]["display"] or inline and
                    (tree[0].get("space_before") != target[0].get("space_before") or
                     group[0].get("vertical-align") != match[0].get("vertical-align") or
                     group[0].get("vertical-align") not in (None, "top", "bottom"))):
                raise ValueError("different panel line contexts")
            request = _grid(target, match, spaces, flush)
            if protocol.request(0, row) == protocol.request(0, request):
                raise ValueError("indistinguishable Grid panels")
            row.update(reference_case=request, inline=inline,
                       compare_baseline=inline and "vertical-align" not in group[0])
        else:
            if inline and (not checks or checks[-1].get("single_inline") or
                           "vertical-align" in group[0]):
                raise ValueError("unsupported inline panel sequence")
            h, ink = panel_reference.fixed(target, match)
            row.update(expected_rectangles=ink, expected_advance=h, single_inline=inline)
        checks.append(row)
    if any(c.get("single_inline") for c in checks[:-1]):
        raise ValueError("inline panel must be final against a block")
    # A short transparent last track can overflow to the reference's painted bottom.
    last = checks[-1]
    single = re.fullmatch(r"\d+px", group[0].get("grid-template-rows", ""))
    if ("expected_advance" in last and not last.get("single_inline") and single
            and len(last["children"]) == 1 and not last["children"][0].get("declarations")
            and not group[0].keys() - {"display", "selected", "grid-template-columns", "grid-template-rows"}):
        last["explicit_height"] = reference.length(single[0])
    return checks


def requests(test, styles, ref, css, name, flush, wrapper, match_wrapper, build):
    if len(test) != len(styles) or len(ref) != len(css) or not test or not ref:
        raise ValueError("incomplete panel document")
    args = test, styles, ref, css, name
    groups, inline = panel_groups.matches(test, styles, ref, css), inline_panels.matches(test, styles)
    if (groups or inline) and wrapper != match_wrapper:
        raise ValueError("different grouped or inline panel contexts")
    if groups:
        return panel_groups.requests(*args, _grid, flush)
    if inline:
        return inline_panels.requests(*args, flush, _grid)
    roots = [i for i, n in enumerate(test) if n["parent"] == -1 and n["tag"] != "p"]
    if roots:
        i = roots[0]
        panels = len(roots) > 1 and all(styles[j].get("display") in GRIDS and "float" not in styles[j] for j in roots)
        positioned = (styles[i].get("float") == "left" and styles[i].get("position") == "relative"
                      and "display" not in styles[i])
        j = i + int(styles[i].get("z-index") == "-1")
        wrapped = (j+1 < len(test) and "display" not in styles[j] and "width" in styles[j]
                   and styles[j+1].get("display") in GRIDS and "height" in styles[j]
                   and styles[j+1].get("position") != "relative" and not any("image" in n for n in test[j:]))
        if panels or positioned or wrapped:
            head, first = caption(test, styles)
            other_head, other = caption(ref, css)
            if wrapper != match_wrapper or head != other_head:
                raise ValueError("different panel captions or wrapping context")
            if panels:
                return _pair(test, styles, first, ref, css, other, name, flush)
            if positioned:
                return [positioned_panels.pair(test, styles, first, ref, css, other, name)]
            return [wrapped_diagrams.pair(test, styles, first, ref, css, other, name, flush)]
    if captioned_blocks.matches(test, styles, ref, css):
        if flush is not False or wrapper != [{}, {}] or wrapper != match_wrapper:
            raise ValueError("unexpected captioned page viewport")
        return [captioned_blocks.pair(*args)]
    return [build(*args, flush=flush)]


def _read(value):
    header, sep, payload = value.partition(" : ")
    frame = list(map(float, header.split()))
    data = list(map(float, payload.split()))
    if (not sep or len(frame) != 3 or min(frame[:2]) <= 0 or not data or len(data) % 7 or
            not all(map(math.isfinite, frame+data))):
        raise ValueError("missing or malformed native panel")
    rects = [data[i:i+7] for i in range(0, len(data), 7)]
    if any(min(r[2:4]) <= 0 or any(not (0 <= c <= 255 and c.is_integer()) for c in r[4:]) for r in rects):
        raise ValueError("invalid native panel fill")
    return frame, rects


def _place(case, rects):
    offset = case.get("panel_offset", {})
    paint = list(case.get("backdrop", []))
    for x, y, w, h, *rgb in rects:
        x += offset.get("shift_x", 0)
        y += offset.get("shift_y", 0)
        if "clip" in case:
            right, bottom = case["clip"]
            w, h = min(x+w, right)-max(x, 0), min(y+h, bottom)-max(y, 0)
            x, y = max(x, 0), max(y, 0)
            if min(w, h) <= 0:
                continue
        paint.append([x, y, w, h, *rgb])
    return paint


def compare(case, value, references):
    try:
        if case.get("label_panel"):
            return panel_groups.compare_labels(case, value, references)
        frame, paint = _read(value)
        if "edge_colors" in case:
            from .alignment_gutters import expand
            paint = expand(case, paint)
        if "reference_case" in case:
            if len(references) != 1 or references[0][0] != "ok":
                raise ValueError("missing native panel match")
            target, expected = _read(references[0][1])
            if case.get("named_panel"):
                expected = _place(case["reference_case"], expected)
            valid = frame[:2] == target[:2] and (not case["compare_baseline"] or frame[2] == target[2])
        else:
            target = case.get("expected_advance")
            expected = case["expected_rectangles"]
            valid = target is None or target == frame[1]
            if "expected_frame" in case:
                valid = frame[:len(target := case["expected_frame"])] == target
            if "explicit_height" in case:
                valid = (frame[1] == case["explicit_height"] and
                         max(y+h for _, y, _, h, *_ in paint) == target)
        if not valid:
            # A baseline mismatch fails even if paint in local coordinates
            # is identical. Keep the independent comparison for diagnosis;
            # any additional pixel differences must remain visible too.
            failure = dict(status="failed", error="different panel geometry", frame=frame, expected_frame=target)
            if isinstance(target, list) and len(target) == 3 and frame[:2] == target[:2] and frame[2] != target[2]:
                actual = _place(case, paint)
                if actual and expected and float_diagrams.contained(actual+expected):
                    return float_diagrams.compare(actual, expected) | failure
            return failure
        if case.get("single_inline") and frame[2] < 32:
            return dict(status="unsupported", reason="inline panel may be offset by the default strut")
        actual = _place(case, paint)
        if not actual or not expected or not float_diagrams.contained(actual+expected):
            raise ValueError("missing or clipped panel paint")
        if any(not (n*16).is_integer() for r in paint for n in r[:4]):
            independent = "reference_case" in case or (
                case.get("exact_block_commands") and "expected_frame" in case and not references)
            if not independent or actual != expected or not stacked_diagrams._visible(expected):
                return dict(status="failed", error="different or empty fractional panel paint",
                            actual=actual, expected_rectangles=expected)
            return dict(status="passed", comparison="identical fractional native panel paint",
                        frame=frame, expected_frame=target, differing_pixels=0)
        return dict(float_diagrams.compare(actual, expected), frame=frame, expected_frame=target)
    except ValueError as error:
        return dict(status="failed", error=str(error))
