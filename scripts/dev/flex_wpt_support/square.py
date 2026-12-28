"""Batch a cascade-only pass; compare independent reference and native RGB."""
from grid_wpt_support import cascade
from .reference_blocks import BODY_WIDTH, fuzzy_limits
from .reference_pixels import compare_ink
from .square_boxes import build
from .square_source import Source
from . import square_observed, square_paint, square_raster, square_local

_TARGETS = {"/css/reference/ref-filled-green-" + name for name in
            ("100px-square.xht", "100px-square-only.html", "200px-square.html")}


def supports(row):
    return (row["type"] == "reftest" and len(row["references"]) == 1 and
            row["references"][0][1] == "==" and
            (row["references"][0][0] in _TARGETS or square_local.supports(row)))


def unsupported(name, error):
    return [dict(kind="unsupported", name=name, reason="solid diagram: " + str(error))]


def collect(folder, rows, browser):
    result, jobs, inputs = {}, [], []
    for name, row in rows.items():
        try:
            if not browser:
                raise ValueError("needs a hidden CSS cascade")
            fixture = Source(folder / name, folder)
            first, expected, stages = fixture.stages(row)
            fuzzy = fuzzy_limits(row["variants"][0]["metadata"])
            case = dict(kind="square", name=name, reference=row["references"][0][0], expected=expected,
                        comparison="caption-relative-solid-rgb", fuzzy=fuzzy)
            jobs.append((case, fixture.images, first, stages, len(inputs)))
            inputs.extend(stages)
        except (OSError, KeyError, IndexError, ValueError, TypeError) as error:
            result[name] = unsupported(name, error)
    if inputs:
        styles = cascade.computed_styles(inputs, browser)
        if len(styles) != len(inputs):
            raise ValueError("incomplete style extraction")
        for case, images, first, stages, start in jobs:
            try:
                snapshots = [build(first, source, styles[start+i], images)
                             for i, source in enumerate(stages)]
                case["boxes"], case["layers"] = snapshots[-1]
                if len(snapshots) > 1:
                    case["before"] = snapshots[0][0]
                    case["during"] = [state[0] for state in snapshots[1:-1]]
                    if (all(case["boxes"] == state[0] for state in snapshots[:-1]) or
                            any(len(case["boxes"]) != len(state[0]) for state in snapshots)):
                        raise ValueError("unsupported dynamic layout")
                square_paint.prepare(case)
                result[case["name"]] = [case]
            except (OverflowError, KeyError, IndexError, ValueError, TypeError) as error:
                result[case["name"]] = unsupported(case["name"], error)
    return result


def compare(case, results):
    if case.get("comparison") in square_observed.MODES:
        return square_observed.compare(case, results, _compose)
    return _compose(case, results)


def _compose(case, results, assets=None):
    planes = []
    run, y = 0, 0
    if len(case["boxes"]) != len(results):
        raise ValueError("missing native result")
    for layer in case["layers"]:
        ink = []
        planes.append((layer["level"], ink))
        native = case["kind"] == "paint" and "index" in layer
        if native:
            i = layer["index"]
            width, height, commands = square_paint.decode(layer["ink"], results[i], assets[i] if assets else None)
        else:
            rects = results[layer["index"]] if "index" in layer else [layer["fixed"]]
            _, _, width, height = rects[0]
        left, right, top, bottom = layer["offset"]
        if run and (not layer["floating"] and layer is not case["layers"][-1] or
                    run + left + width + right > BODY_WIDTH):
            return dict(status="unsupported", reason="wrapping or mixed external floats")
        if native:
            ink.extend([x+run+left, v+y+top, w, h, rgb] for x, v, w, h, rgb in commands)
        else:
            ink.extend(square_raster.draw(rects, layer["ink"], run + left, y + top))
        if layer["floating"]:
            run += left + width + right
        elif not layer["absolute"]:
            y += top + height + bottom
    return compare_ink(case, [r for _, plane in sorted(planes, key=lambda p: p[0]) for r in plane])
