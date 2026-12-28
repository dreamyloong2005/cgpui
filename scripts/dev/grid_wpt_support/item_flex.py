"""Percentage max-height on a scrolling item inside a Grid/Flex/Flex/Grid tree."""
from . import boxes, cascade, diagram, protocol, reference, viewport
from .parsing_cases import case
from .reftest_sources import source

NAME = "grid-items/grid-item-overflow-auto-max-height-percentage.html"
REF = NAME.replace(".html", "-ref.html")
FONT = {"font-family": "monospace", "line-height": "16px", "selected": True}
AUTO = {"overflow-x": "auto", "overflow-y": "auto"}


def _request(doc, styles, test):
    nodes = doc["nodes"]
    if (doc["images"] or viewport.origin(styles, diagram=True) is not True or
            [n["parent"] for n in nodes] != [-1, 0, 1, 2, 3, 3, 5] or
            any(n["tag"] != "div" or n["text"].strip(reference.SPACE) for n in nodes) or
            any(not FONT.items() <= s.items() for s in styles)):
        raise ValueError("unexpected nested flex document")
    root, sidebar, control, grid, empty, port, block = [
        {k: v for k, v in s.items() if k not in FONT} for s in styles]
    if (root.get("display") != "grid" or root.keys() != ({"display", "height"} if test else {"display"}) or
            sidebar.get("display") != "flex" or sidebar.get("flex-basis") != "0%" or
            sidebar.get("flex-grow") != "1" or ("height" in sidebar) != test or
            sidebar.keys() - {"display", "flex-basis", "flex-grow", "background-color", "height"} or
            control != AUTO | {"display": "flex"} or grid.get("display") != "grid" or
            grid.keys() != {"display", "grid-template-columns", "grid-template-rows", *AUTO} or
            any(grid[k] != "hidden" for k in AUTO) or empty or
            not AUTO.items() <= port.items() or ("max-height" in port) != test or
            port.keys() - {"grid-row-start", "grid-row-end", "max-height", *AUTO} or
            block.keys() != {"height", "background-color"}):
        raise ValueError("unsupported percentage flex context")
    if test and (not sidebar["height"].endswith("%") or not port["max-height"].endswith("%")):
        raise ValueError("expected percentage height and max-height")
    # The outer flex declaration is inert on a Grid item. The two
    # overflow:auto elements clip at zero scroll offset with overlay bars.
    def item(style):
        b = boxes.dimensions({k: v for k, v in style.items() if k not in AUTO})
        if AUTO.items() <= style.items():
            b.update(scrollable_x=True, scrollable_y=True, hidden=True)
        if "background-color" in style:
            diagram.put_color(b, "fill", reference.color(style["background-color"]))
        return b

    return case(nodes[0]["line"], "reftest", boxes.template(root), "item-flex",
                context=boxes.root_box(root, {"width": "800px"}),
                children=[item(sidebar), item(control), dict(boxes.dimensions(grid), template=boxes.template(grid)),
                          item(empty), item(port), item(block)])


def pair(grid, name, ref, browser):
    if name != NAME or ref != REF:
        raise ValueError("unexpected flex reference")
    a, b = [source(grid/f, grid) for f in (name, ref)]
    first, second = cascade.computed_styles([a, b], browser)
    actual, expected = _request(a, first, True), _request(b, second, False)
    if protocol.request(0, actual) == protocol.request(0, expected):
        raise ValueError("lost percentages in flex diagram")
    return actual | dict(reference_case=expected, reference=ref, viewport_profile="overlay")
