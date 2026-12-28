"""Static checkLayout snapshots of independent Level 3 containers."""
import math
import re

from . import boxes, cascade, diagram, lanes_diagram, lanes_minima, lanes_percentages, lanes_phases
from . import lanes_baselines, lanes_flex, lanes_list, lanes_offsets, reference, viewport
from .fixtures import Fixture
from .measurements import METRICS, metrics
from .parsing_cases import case, unsupported

ROOT = {"display", "width", "height", "min-width", "min-height", "max-width", "max-height",
        "box-sizing", "grid-template-columns", "grid-template-rows", "position", "float",
        "background-color", "selected"} | reference.BORDER
ITEM = {"width", "height", "background-color", "grid-column-start", "grid-row-start"}
REPEAT = re.compile(r"repeat\(auto-fill, (auto|\d+(?:\.\d+)?(?:px|%))\)")


def checks(node, index, context):
    for key, authored in metrics(node).items():
        metric = METRICS.get(key)
        if key not in ("data-expected-width", "data-expected-height", "data-offset-x", "data-offset-y"):
            raise ValueError("unsupported grid-lanes checkLayout metric: " + key)
        adjust = 0
        if metric in ("x", "y"):
            if not index:
                raise ValueError("lane offset outside relative container")
            # Native child bounds are relative to the outer border edge;
            # CSSOM offsetLeft/Top use the offsetParent padding edge.
            adjust = -context.get("border_left" if metric == "x" else "border_top", 0)
        value = float(authored)
        if not math.isfinite(value):
            raise ValueError("nonfinite lane expectation")
        yield dict(index=index, key=metric, value=value, authored=authored, attribute=key,
                   mode="offset", line=node["line"], adjust=adjust)


def snapshot(nodes, styles, children, root):
    style, node = styles[root], nodes[root]
    if (style.get("display") != "grid-lanes" or style.keys() - ROOT or
            style.get("position") != "relative" or style.get("float") not in (None, "left") or
            node["tag"] != "div" or node["text"].strip() or not 1 <= len(children[root]) <= 128):
        raise ValueError("expected a relative grid-lanes container with direct items")
    parent = node["parent"]
    wrapper = {}
    if parent >= 0:
        wrapper = styles[parent]
        if (nodes[parent]["parent"] != -1 or nodes[parent]["tag"] != "div" or
                wrapper.keys() - {"width", "height"} or children[parent] != [root] or
                nodes[parent]["text"].strip()):
            raise ValueError("expected an independent fixed block around grid lanes")
    tracks = style.keys() & {"grid-template-columns", "grid-template-rows"}
    if len(tracks) != 1 or not (repeat := REPEAT.fullmatch(style[next(iter(tracks))])):
        raise ValueError("missing or unsupported grid-lanes auto-repeat")
    rows = "grid-template-rows" in tracks
    axis, cross, start = (("height", "width", "grid-row-start") if rows else
                          ("width", "height", "grid-column-start"))
    box = boxes.root_box(style, wrapper)
    if any(k.endswith("_percent") for k in box):
        raise ValueError("unresolved grid-lanes percentage")
    diagram.stroke(box, style, True)
    box.update(grid_profile=1, lane_rows=rows, lane_intrinsic=axis not in box)
    assertions = list(checks(node, 0, box))
    leaves = []
    for i in children[root]:
        child, item = nodes[i], styles[i]
        if (child["tag"] != "div" or item.keys() - ITEM or children[i] or
                item.get(start) not in (None, "-2") or
                ({"grid-row-start", "grid-column-start"} - {start}) & item.keys()):
            raise ValueError("unsupported auto-repeat lane leaf")
        leaf = boxes.dimensions(item)
        text = " ".join(child["text"].split())
        if text:
            # Bounded ASCII labels with the host's default font; never
            # approximate default font advances with Ahem glyphs.
            if (not repeat[1].endswith("%") or not re.fullmatch(r"[A-Za-z0-9 ]{1,24}", text) or
                    style.get(axis) in ("min-content", "max-content") or cross not in box):
                raise ValueError("unsupported lane text contribution")
            leaf.update({f"label_{k}": ord(c) for k, c in enumerate(text)})
        # With empty fixed-size leaves intrinsic min/max contributions
        # coincide. Do not extend that equivalence to arbitrary content.
        if ((axis not in leaf and leaf.get(axis + "_percent") != 100) or
                cross + "_percent" in leaf or (not text and cross not in leaf)):
            raise ValueError("unknown lane contribution")
        leaves.append(leaf)
        assertions.extend(checks(child, len(leaves), box))
    if not assertions:
        raise ValueError("missing authored lane geometry")
    css = boxes.template(style)
    return case(node["line"], "geometry", css, context=box, children=leaves, checks=assertions)


def snapshots(nodes, styles, minima=False, percentages=False):
    if styles is None:
        raise ValueError("browser lacks grid-lanes CSS cascade support")
    if percentages:
        lanes_percentages.document(styles)
    elif viewport.origin(styles):
        raise ValueError("unexpected viewport margins for lane snapshots")
    children = [[] for _ in nodes]
    active = []
    for i, (node, style) in enumerate(zip(nodes, styles, strict=True)):
        if node["parent"] >= 0:
            children[node["parent"]].append(i)
        if style.get("selected"):
            active.append(i)
    if not active:
        raise ValueError("no matching grid-lanes container")
    if minima:
        return [lanes_minima.snapshot(nodes, styles, children, i, checks) for i in active]
    if percentages:
        return [lanes_percentages.snapshot(nodes, styles, children, i, checks) for i in active]
    return [snapshot(nodes, styles, children, i) for i in active]


def phase(nodes, styles):
    if styles is None:
        raise ValueError("browser lacks grid-lanes CSS cascade support")
    if len(styles) != len(nodes):
        raise ValueError("incomplete lane phase cascade")
    flush = viewport.origin(styles)
    root, = [i for i, style in enumerate(styles) if style.get("selected")]
    if nodes[root]["parent"] != -1:
        raise ValueError("expected a top-level lane target")
    leaves = [i for i, n in enumerate(nodes) if n["parent"] == root]
    tree = [nodes[root], *(dict(nodes[i], parent=0) for i in leaves)]
    css = [dict(styles[i]) for i in [root, *leaves]]
    css[0].pop("selected")
    # The same native host measures and paints these flat, text-free
    # trees. Here compare CSSOM box bounds, not a painted reference.
    request = lanes_diagram.request(tree, css, 0, flush)
    assertions = [a for i, node in enumerate(tree) for a in checks(node, i, request["context"])]
    if not assertions or (css[0].get("position") != "relative" and
                          any(a["key"] in ("x", "y") for a in assertions)):
        raise ValueError("missing lane phase geometry or relative offsetParent")
    request.update(kind="geometry", checks=assertions)
    return request


def observations(fixture, name):
    if fixture.loose_text or fixture.stack:
        raise ValueError("unexpected lane markup")
    if name.startswith("grid-lanes/invalidation/"):
        return lanes_phases.stages(fixture), True
    if name == lanes_flex.NAME:
        return lanes_flex.stages(fixture), False
    if name == lanes_list.NAME:
        return lanes_list.stages(fixture), False
    if name in lanes_baselines.SHIM:
        if (fixture.changes or any(fixture.document_attrs.values()) or len(fixture.scripts) != 1 or
                not re.fullmatch(r'\s*checkLayout\("\.grid-lanes"\);\s*', fixture.scripts[0])):
            raise ValueError("expected a single static baseline check")
        return fixture.stages(), False
    if (not lanes_minima.matches(name) and any(s.strip() for s in fixture.scripts)
            or fixture.document_attrs.get("html") or
            fixture.document_attrs.get("body", {}).keys() != {"onload"}):
        raise ValueError("expected a static grid-lanes checkLayout load")
    stages = fixture.stages()
    if len(stages) != 1:
        raise ValueError("expected a single grid-lanes snapshot")
    return stages, False


def collect(grid, paths, browser):
    results, inputs = {}, []
    for name in paths:
        try:
            if not (name.startswith(("grid-lanes/track-sizing/auto-repeat/", "grid-lanes/invalidation/"))
                    or lanes_minima.matches(name) or lanes_percentages.matches(name)
                    or lanes_baselines.matches(name) or lanes_offsets.NAME.fullmatch(name)
                    or name in (lanes_flex.NAME, lanes_list.NAME)):
                raise ValueError("unsupported grid-lanes checkLayout host")
            if browser is None:
                raise ValueError("needs Chromium for CSS cascade; use --browser")
            if lanes_offsets.NAME.fullmatch(name):
                results[name] = [lanes_offsets.probe(grid, name, browser, checks)]
                continue
            driver = name.startswith("grid-lanes/invalidation/") or name == lanes_flex.NAME
            reader = lanes_phases.Document if driver else Fixture
            fixture = (lanes_list.Document if name == lanes_list.NAME else reader)(grid / name, grid)
            stages, replay = observations(fixture, name)
            batch = []
            for step, (selector, nodes) in enumerate(stages, 1):
                data = dict(css="\n".join(fixture.css), selector=selector, nodes=nodes,
                            check_wrapper=True, lanes=True)
                lanes_diagram.verify_css(data)
                batch.append((name, step if replay else None, data))
            inputs.extend(batch)
        except ValueError as error:
            results[name] = [unsupported(1, str(error))]
    if inputs:
        batches = cascade.computed_styles([data for _, _, data in inputs], browser)
        for (name, step, data), styles in zip(inputs, batches, strict=True):
            try:
                if step:
                    cases = [phase(data["nodes"], styles)]
                elif name == lanes_flex.NAME:
                    cases = list(lanes_flex.probes(data["nodes"], styles, checks))
                elif name == lanes_list.NAME:
                    cases = list(lanes_list.probes(data["nodes"], styles))
                elif name in lanes_baselines.SHIM:
                    cases = list(lanes_baselines.shims(data["nodes"], styles, checks))
                elif lanes_baselines.matches(name):
                    cases = [lanes_baselines.snapshot(data["nodes"], styles, checks)]
                else:
                    cases = snapshots(data["nodes"], styles, lanes_minima.matches(name),
                                      lanes_percentages.matches(name))
            except ValueError as error:
                cases = [unsupported(1, str(error))]
            if step:
                cases[0].update(layout_phase=step, layout_selector=data["selector"],
                                layout_replay="inert-snapshot")
            results.setdefault(name, []).extend(cases)
    return results
