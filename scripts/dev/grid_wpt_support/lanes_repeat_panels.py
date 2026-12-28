"""Auto-fill named lines in inline frames and grouped tracks in fixed holders."""
import re

from . import diagram, lanes_diagram, lanes_series, protocol, reference
from .lanes_repeat import BASE
from .reftest_header import caption

PATH = re.compile(BASE + r"(?:column-auto-repeat-01[45]|row-auto-repeat-01[34])\.html")
HOLDER = {"width", "height", "border-bottom-width", "border-bottom-color", "border-bottom-style", "selected"}


def _groups(nodes, styles, lanes):
    head, start = caption(nodes, styles)
    indices = [i for i in range(start, len(nodes)) if nodes[i]["parent"] == -1]
    if not 1 <= len(indices) <= 64:
        raise ValueError("unexpected repeat panel count")
    for first, end in zip(indices, [*indices[1:], len(nodes)], strict=True):
        if any(n["tag"] != "div" or n["text"].strip() or "image" in n
               for n in nodes[first:end]):
            raise ValueError("unsupported repeat panel content")
        outer = styles[first]
        holder = "display" not in outer
        if holder and (outer.keys() - HOLDER or outer.get("border-bottom-style") != "solid" or
                       any(reference.length(outer.get(k, "0px")) <= 0
                           for k in ("width", "height", "border-bottom-width"))):
            raise ValueError("unsupported auto-repeat holder")
        i = first + holder
        if (end <= i+1 or holder and nodes[i]["parent"] != first or
                any(n["parent"] != i for n in nodes[i+1:end])):
            raise ValueError("unexpected auto-repeat panel nesting")
        css = dict(styles[i])
        rows = "grid-template-rows" in css
        align = css.pop("vertical-align", "baseline")
        display = ("grid-lanes" if lanes else "grid")
        if (css.get("display") != (display if holder else "inline-"+display) or
                css.keys() - reference.BORDER - {"display", "width", "height", "selected",
                     "background-color", "row-gap", "column-gap", "grid-template-rows" if rows else
                     "grid-template-columns"} or
                "repeat(auto-fill," not in css.get("grid-template-rows" if rows else "grid-template-columns", "") or
                "background-color" not in css or
                any(reference.length(css.get("border-"+d+"-width", "0px")) <= 0 for d in reference.SIDES) or
                not holder and (end != i+2 or align != ("baseline" if rows else "top"))):
            raise ValueError("unsupported repeat panel formatting context")
        for leaf in styles[i+1:end]:
            if (leaf.keys() - {"selected", "background-color", "width", "height",
                               "grid-column-start", "grid-row-start"} or
                    leaf.get("height" if rows else "width") != "100%" or
                    reference.length(leaf.get("width" if rows else "height", "0px")) <= 0 or
                    "background-color" not in leaf):
                raise ValueError("unexpected repeated leaf")
        tree = [dict(n, parent=0 if j else -1) for j, n in enumerate(nodes[i:end])]
        style = [css, *styles[i+1:end]]
        parent = {"width": outer["width"]} if holder else {}
        request = (lanes_diagram.request(tree, style, 0, False, parent) if lanes
                   else diagram.request(tree, style, 0, parent=parent))
        if lanes:
            # Resolve the 100% item size in layout_grid_lane_boxes, not
            # by multiplying fractional implicit tracks by 100 in the host.
            request["context"]["lane_flow"] = True
        request.update(property="lane-frame")
        shell = (head, rows, align, outer if holder else nodes[first].get("space_before"))
        yield shell, request


def requests(nodes, styles, ref, ref_styles, name):
    frames = []
    for (a, test), (b, target) in zip(_groups(nodes, styles, True), _groups(ref, ref_styles, False), strict=True):
        if a != b:
            raise ValueError("different holders or inline break opportunities")
        test.update(reference=name, reference_case=target, repeat_panel=True, frame_index=len(frames))
        frames.append(test)
    return frames


def compare(request, value, references, paint):
    target = request.get("reference_case")
    if (len(references) != 1 or references[0][0] != "ok" or not target or
            protocol.request(0, request) == protocol.request(0, target)):
        return dict(status="failed", error="missing independent repeat panel")
    try:
        a, left = lanes_series._frame(value)
        b, right = lanes_series._frame(references[0][1])
        actual, expected = paint(left), paint(right)
    except ValueError as error:
        return dict(status="failed", error=f"invalid native repeat frame: {error}")
    # The two fixed holder frames may overlap. Comparing the complete
    # un-clipped native command sequences in order preserves that overlap.
    # For baseline-aligned row frames the only child is empty. Its
    # synthesized baseline is the bottom of its identical painted box.
    if (a != b or actual != expected or len(actual) < 5 or actual[0][:4] != [0, 0, *a] or
            any(min(command[2:4]) <= 0 for command in actual)):
        return dict(status="failed", error="different native repeat panel", actual_size=a, expected_size=b,
                    actual=actual, expected_rectangles=expected)
    return dict(status="passed", comparison="exact native repeat frame and ordered commands",
                frame_size=a, differing_pixels=0)
