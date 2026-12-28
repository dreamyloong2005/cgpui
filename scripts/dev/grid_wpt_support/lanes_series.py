"""Compare independent native block frames at the same flow positions.

Only translate stacks with the same margins and integer origins. A frame
passes only when native block advances agree as well as the entire paint.
Sibling positions depend on height, not a transparent block's inline
extent. A prescribed width is checked against its own source on each side.
"""
import math

from . import boxes, protocol, reference, lanes_scrollport, lanes_containment, lanes_writing

MARGINS = tuple("margin-" + side for side in ("top", "right", "bottom", "left"))


def _parts(nodes, styles, first, flush):
    roots = [i for i in range(first, len(nodes)) if nodes[i]["parent"] == -1]
    if not roots or roots[0] != first or len(roots) > 64:
        raise ValueError("invalid grid-lanes frame count")
    for start, end in zip(roots, [*roots[1:], len(nodes)], strict=True):
        root = dict(styles[start])
        if (root.get("display") not in ("grid", "grid-lanes") or
                root.keys() & {"clear", "float", "writing-mode", "direction", *reference.SIDES}):
            raise ValueError("expected consecutive block grid frames")
        margins = tuple(boxes.px(root.pop(k, "0px")) for k in MARGINS)
        if any(v < 0 or not float(v).is_integer() for v in margins):
            raise ValueError("unsupported stacked grid margins")
        # Auto block width consumes the available inline space after
        # subtracting both margins and the block's own decorations.
        if "width" not in root and (margins[1] or margins[3]):
            width = boxes.root_box(styles[start], {"width": "800px" if flush else "784px"})["width"]
            root["width"] = f"{width:g}px"
        tree = [nodes[start]]
        for node in nodes[start+1:end]:
            if not start <= node["parent"] < start+len(tree):
                raise ValueError("invalid grid frame parent")
            tree.append(dict(node, parent=node["parent"]-start))
        yield tree, [root, *styles[start+1:end]], margins


def requests(test, styles, ref, ref_styles, name, flush, build, caption):
    head, start = caption(test, styles)
    if not start and lanes_containment.matches(styles, start):
        return [lanes_containment.pair(test, styles, ref, ref_styles, name, flush)]
    if (not start and not flush and len(styles) == 6 and styles[0].get("width") == "max-content" and
            styles[1].get("contain") == "size" and styles[1].get("display") == "grid-lanes"):
        return lanes_writing.requests(test, styles, ref, ref_styles, name)
    if styles[start].get("display") == "grid-lanes" and styles[start].get("overflow-x") == "auto":
        return [lanes_scrollport.request(test, styles, ref, ref_styles, name, caption)]
    roots = [i for i in range(start, len(test)) if test[i]["parent"] == -1]
    if (styles[start].get("display") != "grid-lanes" or
            (len(roots) == 1 and not styles[start].keys() & set(MARGINS))):
        return [build(test, styles, ref, ref_styles, name, flush, lanes=True)]
    ref_head, first = caption(ref, ref_styles)
    if head != ref_head:
        raise ValueError("different explanatory paragraphs")
    a = list(_parts(test, styles, start, flush))
    b = list(_parts(ref, ref_styles, first, flush))
    if len(a) != len(b):
        raise ValueError("different grid frame counts")
    editable = any("contenteditable" in node.get("attrs", {}) for node in test + ref)
    if editable and not any(part[0][0].get("attrs", {}).get("contenteditable") == "true" for part in a):
        raise ValueError("missing visible editing host")
    results = []
    for l, r in zip(a, b, strict=True):
        if l[2] != r[2] or l[1][0]["display"] != "grid-lanes":
            raise ValueError("different grid frame margins or formatting contexts")
        check = build(*l[:2], *r[:2], name, flush, lanes=True)
        target = check.get("reference_case")
        if not target or check.get("property") or target.get("property"):
            raise ValueError("expected paired native grid frames")
        check.update(property="lane-frame", frame_index=len(results), frame_margins=l[2])
        target["property"] = "lane-frame"
        if editable:
            for (nodes, css, _), request in ((l, check), (r, target)):
                state = nodes[0].get("attrs", {}).get("contenteditable")
                if (len(nodes) != 1 or nodes[0]["text"] or state not in ("true", "false")
                        or "fill_r" not in request["context"] or css[0].get("grid-template-rows", "auto") != "auto"
                        or css[0].keys() - {"display", "selected", "background-color",
                                           "grid-lanes-direction", "font-size", "grid-template-rows"}):
                    raise ValueError("unsupported editing frame")
                request["context"]["empty_editable"] = state == "true"
            if check["context"]["empty_editable"] != target["context"]["empty_editable"]:
                raise ValueError("different editing states")
        results.append(check)
    return results


def _frame(value, empty=False):
    header, paint = value.split(" : ", 1)
    w, h = map(float, header.split())
    valid = (h == 0 and not paint) if empty else (h > 0 and paint)
    if not (math.isfinite(w) and math.isfinite(h) and 0 < w and valid):
        raise ValueError("invalid grid frame bounds or missing paint")
    return (w, h), paint


def _contained(data, height):
    # Check the actual command bounds, including native glyph coverage.
    fields, i = data.split(), 0
    while i < len(fields):
        glyph = fields[i] == "G"
        count = int(fields[i+2]) if glyph else 1
        if not 1 <= count <= 256:
            raise ValueError("invalid frame glyph count")
        if glyph:
            i += 3
        for _ in range(count):
            x, y, w, h = map(float, fields[i:i+4])
            if not (0 <= x <= x+w <= 800 and 0 <= y <= y+h <= height):
                return False
            i += 8 if glyph else 7
    return i == len(fields)


def compare(case, value, references, compare_paint):
    if case.get("empty_lane_root"):
        try:
            size, _ = _frame(value, empty=True)
            if references or case.get("children") or size != (case["context"]["width"], 0):
                raise ValueError("unexpected empty lane dimensions")
            return dict(status="passed", frame_size=size, comparison="zero block advance and no paint after caption",
                        differing_pixels=0)
        except ValueError as error:
            return dict(status="failed", error=str(error))
    target = case.get("reference_case")
    if (not target or len(references) != 1 or references[0][0] != "ok" or
            protocol.request(0, target) == protocol.request(0, case)):
        return dict(status="failed", error="missing independent grid frame")
    try:
        empty = case["context"].get("empty_editable") is False
        actual, a = _frame(value, empty)
        expected, b = _frame(references[0][1], empty)
        def matches_width(size, request):
            context = request["context"]
            if "width" not in context:
                return True
            width = context["width"] + sum(context.get(edge + "_" + side, 0)
                                            for edge in ("padding", "border") for side in ("left", "right"))
            return size[0] == width
        if (actual[1] != expected[1] or not matches_width(actual, case)
                or not matches_width(expected, target)):
            return dict(status="failed", actual_size=actual, expected_size=expected,
                        error="different native grid frame sizes")
        w, h = actual
        if empty:
            return dict(status="passed", frame_size=actual, reference_size=expected,
                        comparison="zero block advance and empty paint", differing_pixels=0)
        # Normal font metrics can give the editing strut fractional
        # height. A single identical full-box fill at identical native
        # bounds proves equivalence at every possible raster origin.
        if case["context"].get("empty_editable"):
            def fill(request):
                return [0, 0, w, h, *(request["context"]["fill_" + key] for key in "rgb")]
            if (actual != expected or a != b or w > 800 or h > 600 or
                    list(map(float, a.split())) != fill(case) or fill(case) != fill(target)):
                return dict(status="failed", error="different native empty editing paint",
                            actual=a, reference_paint=b)
            return dict(status="passed", frame_size=actual, reference_size=expected,
                        comparison="identical full editing strut fill", differing_pixels=0)
        if h > 600 or max(w, expected[0]) > 800 or not h.is_integer() or not _contained(b, h):
            # Identical unrounded advances, fills and complete glyph masks
            # prove equivalence even where neighboring line boxes intersect.
            from . import lanes_visual_paint as exact
            if (case["context"].get("lane_flow") and value == references[0][1] and
                    all(exact.complete_text_frame(row, actual, a) for row in (case, target))):
                return exact.compare(case, value, references)
            return dict(status="unsupported", reason="overlapping or fractional native frames")
        if not _contained(a, h):
            return dict(status="failed", error="overflowing lane frame")
        # Both command streams are still compared at full resolution.
        clean = case | {"property": "", "reference_case": target | {"property": ""}}
        return compare_paint(clean, a, [("ok", b)]) | {"frame_size": actual, "reference_size": expected}
    except (ValueError, IndexError, OverflowError) as error:
        return dict(status="failed", error=f"bad native grid frame: {error}")
