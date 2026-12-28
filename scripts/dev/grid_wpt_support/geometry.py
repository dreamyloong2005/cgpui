"""Translate check-layout-th.js box data into CGPUI layout assertions."""
import math
from collections import defaultdict

from . import cascade, lanes_geometry, layout_hosts, layout_relations, positioned, table_baselines
from . import layout_atomic_baselines, layout_flex_rows, layout_grid_model, layout_scroll_frames
from . import layout_first_line, layout_nested_baselines, layout_scroll_offsets
from .fixtures import Fixture
from .geometry_offsets import body_line, body_strut, inline_lines
from .measurements import EDGES, SCROLL
from .protocol import flatten
from .parsing_cases import unsupported


def collect(grid, paths, browser):
    results, inputs, sources, lanes = defaultdict(list), [], [], []
    for name in paths:
        if name.startswith("grid-lanes/"):
            lanes.append(name)
            continue
        if positioned.matches(grid / name):
            results[name].extend(positioned.cases(grid / name))
            continue
        try:
            if name in layout_atomic_baselines.DIGESTS:
                results[name].extend(layout_atomic_baselines.cases(grid / name, name))
                continue
            if name in table_baselines.DIGESTS:
                results[name].extend(table_baselines.cases(grid / name, name))
                continue
            if browser is None:
                raise ValueError("needs Chromium for CSS cascade; use --browser")
            if name in layout_first_line.DIGESTS:
                results[name].extend(layout_first_line.cases(grid, name, browser))
                continue
            if name == layout_flex_rows.NAME:
                results[name].extend(layout_flex_rows.cases(grid, browser))
                continue
            if name == layout_nested_baselines.NAME:
                results[name].extend(layout_nested_baselines.cases(grid, browser))
                continue
            if name in layout_grid_model.DIGESTS:
                results[name].extend(layout_grid_model.cases(grid, name, browser))
                continue
            if name in layout_scroll_frames.DIGESTS:
                results[name].extend(layout_scroll_frames.cases(grid, name, browser))
                continue
            if name in layout_scroll_offsets.DIGESTS:
                layout_scroll_offsets.verify(grid / name, name)
            fixture = Fixture(grid / name, grid)
            strut = body_strut(fixture)
            stages = fixture.stages()
            viewport = layout_hosts.viewport(fixture, stages)
            for phase, (selector, nodes) in enumerate(stages, 1):
                inputs.append(dict(selector=selector, css="\n".join(fixture.css), nodes=nodes,
                                   check_wrapper=viewport))
                sources.append((name, strut, phase if len(stages) > 1 else None))
        except ValueError as error:
            results[name].append(unsupported(1, str(error)))
    if inputs:
        styles = cascade.computed_styles(inputs, browser)
        for (name, strut, phase), data, computed in zip(sources, inputs, styles, strict=True):
            if name in layout_scroll_offsets.DIGESTS:
                try:
                    results[name].extend(layout_scroll_offsets.cases(name, data["nodes"], computed))
                except ValueError as error:
                    results[name].append(unsupported(1, str(error)))
                continue
            line = body_line(data["nodes"], computed, strut)
            if not line:
                computed = inline_lines(data["nodes"], computed)
            for case in layout_hosts.cases(*(line or (data["nodes"], computed))):
                if phase:
                    case.update(layout_phase=phase, layout_selector=data["selector"])
                if line and case["kind"] == "geometry":
                    case["inline_limit"] = 784  # existing adapter's available viewport width
                results[name].append(case)
    if lanes:
        results.update(lanes_geometry.collect(grid, lanes, browser))
    return results


def _offset_extent(rects, index, key):
    # offsetLeft + offsetWidth rounds its two operands independently.
    if key not in ("width", "right"):
        raise ValueError("expected offset width or right edge")
    width = math.floor(rects[4 * index + 2] + .5)
    return width + (math.floor(rects[4 * index] + .5) if key == "right" else 0)


def compare_bounds(case, value):
    if case.get("property") == "scroll-frame":
        value = layout_scroll_frames.calibrate(case, value)
    bounds, _, data = value.partition(":")
    data, sep, size = data.partition(":")
    scroll = list(map(float, size.split()))
    if case.get("context", {}).get("measure_scroll"):
        if len(scroll) != 2 or not all(math.isfinite(s) and s >= 0 for s in scroll):
            raise ValueError("invalid native scroll extent")
    elif sep:
        raise ValueError("unexpected native scroll extent")
    rects = list(map(float, bounds.split()))
    edges = list(map(float, data.split()))
    if len(edges) != len(rects) * 2 or not all(map(math.isfinite, edges)):
        raise ValueError("invalid native edge geometry")
    if not rects or len(rects) % 4 or not all(map(math.isfinite, rects)):
        raise ValueError("invalid native geometry")
    if len(rects) != 4 * (1 + sum(1 for _ in flatten(case.get("children", [])))):
        raise ValueError("missing or extra native child geometry")
    if not case["checks"]:
        raise ValueError("no geometry expectations")
    if "inline_limit" in case and rects[2] > case["inline_limit"]:
        return dict(status="unsupported", reason="body-relative inline grids may wrap")
    differences = []
    for ordinal, check in enumerate(case["checks"]):
        if check["mode"] in ("offset-relation", "rect-baseline"):
            if difference := layout_relations.difference(check, rects):
                differences.append({**check, **difference, "ordinal": ordinal})
            continue
        for key in ("index", "relative_to"):
            i = check.get(key, 0)
            if type(i) is not int or not 0 <= i < len(rects) // 4:
                raise ValueError("invalid native geometry index")
        if check["mode"] == "offset-le":
            actual = _offset_extent(rects, check["index"], check["key"])
            limit = (_offset_extent(rects, check["relative_to"], check["key"])
                     if "relative_to" in check else check["value"])
            if actual > limit:
                differences.append({**check, "ordinal": ordinal, "actual": actual, "limit": limit})
            continue
        if check["key"] in SCROLL:
            if not scroll or check["index"] != 0:
                raise ValueError("missing root grid snapshot")
            actual = scroll[SCROLL.index(check["key"])]
        elif check["key"] in EDGES:
            actual = edges[8 * check["index"] + EDGES.index(check["key"])]
        else:
            axis = ("x", "y", "width", "height").index(check["key"])
            actual = rects[4 * check["index"] + axis]
            if "relative_to" in check:
                actual -= rects[4 * check["relative_to"] + axis]
        actual += check.get("adjust", 0)
        if check["mode"] == "offset":
            # CSSOM View offset* are integers; WPT assert_tolerance is < 1.
            actual = math.floor(actual + 0.5) + math.floor(check.get("client", 0) + 0.5)
            passed = abs(actual - check["value"]) < 1
        elif check["mode"] == "rect":
            passed = abs(actual - check["value"]) < 1
        elif check["mode"] == "css":
            # check-layout-th.js compares the serialized number, without px.
            actual = str(int(actual)) if actual.is_integer() else str(actual)
            passed = actual == check["authored"]
        elif check["mode"] == "exact":
            passed = abs(actual - check["value"]) <= .001
        elif check["mode"] == "equals":
            passed = actual == check["value"]
        else:
            raise ValueError("unknown geometry comparison")
        if not passed:
            differences.append({**check, "ordinal": ordinal, "actual": actual})
    return dict(status="failed" if differences else "passed", differences=differences,
                actual=rects, used_edges=edges, **({"scroll_size": scroll} if scroll else {}))
