"""Static independent Grid Lanes crash triggers; keep the authored repeats."""
import re

from .boxes import root_box
from .parsing_cases import TRACKS, case


def empty_repeat(nodes, styles):
    if (len(nodes) != 1 or nodes[0]["tag"] != "div" or nodes[0]["parent"] != -1 or
            nodes[0]["text"].strip() or nodes[0].get("offsets")):
        raise ValueError("expected a single empty grid-lanes block")
    style, = styles
    tracks = style.keys() & set(TRACKS)
    if (style.get("display") != "grid-lanes" or len(tracks) != 1 or
            style.keys() - tracks - {"display", "width", "height"}):
        raise ValueError("expected one independent grid-lanes repeat axis")
    prop, = tracks
    value = style[prop]
    if not re.search(r"(?<![\w-])repeat\(\s*auto-(?:fit|fill)\s*,", value):
        raise ValueError("missing lane auto-repeat trigger")
    if any(not re.fullmatch(r"\d+(?:\.\d+)?px", style[axis])
           for axis in ("width", "height") if axis in style):
        raise ValueError("unsupported lane host size")

    # The block fills the viewport's normal-flow inline space. Its auto
    # height is indefinite, not an explicit 0px or a viewport percentage.
    # The profile selects native L3 syntax and layout instead of dropping
    # intrinsic repeats as an ordinary two-dimensional Grid would.
    rows = prop == "grid-template-rows"
    context = root_box(style, {})
    context.update(grid_profile=1, lane_rows=rows,
                   lane_intrinsic=("height" if rows else "width") not in context)
    return case(nodes[0]["line"], "crash", f"{prop}:{value}", prop, "no crash",
                context=context, children=[])
