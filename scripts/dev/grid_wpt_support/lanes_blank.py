"""A pinned, intentionally blank match requires both zero-area boxes and no paint."""
from hashlib import sha256

from . import cascade, external_assets, geometry, lanes_diagram, reference, viewport
from .reftest_sources import fixture_input

REF = "../reference/blank.html"


def pair(grid, name, browser):
    ref = grid / REF
    if (not ref.is_file() or
            sha256(ref.read_bytes()).hexdigest() != external_assets.REFERENCES["css/reference/blank.html"]):
        raise ValueError("unverified blank reference")
    fixture = fixture_input(name, grid, True)
    nodes = fixture["nodes"]
    if (fixture["images"] or [n["parent"] for n in nodes] != [-1, 0, 0, 0] or
            any(n["tag"] != "div" or n["text"].strip(reference.SPACE) for n in nodes)):
        raise ValueError("expected a single empty row auto-repeat diagram")
    styles, = cascade.computed_styles([fixture], browser)
    if not styles or viewport.origin(styles, diagram=True) is not False:
        raise ValueError("expected grid-lanes with default margins")
    root, *items = styles
    fields = {"selected", "background-color"}
    if (root.keys() - fields != {"display", "grid-template-rows", "fit-tolerance"} or
            root["display"] != "grid-lanes" or root["grid-template-rows"] != "repeat(auto-fill, auto)" or
            root["fit-tolerance"] != "0px" or
            any(s.keys() - fields != {"width", "height"} or s["height"] != "100%" or
                reference.length(s["width"]) <= 0 for s in items) or
            any(reference.color(s.get("background-color", "transparent")) in (None, [255]*3) for s in styles)):
        raise ValueError("expected opaque percentage-height row lanes")
    row = lanes_diagram.request(nodes, styles, 0, False)
    row.update(property="lane-blank", reference=REF)
    return row


def compare(case, value, references):
    bounds, sep, paint = value.partition("|")
    if not sep or references or case.get("reference") != REF or paint.strip():
        return dict(status="failed", error="expected an authenticated blank match with no native paint", actual=value)
    # An empty paint list alone could mean a missing root or skipped children.
    # The indefinite block axis resolves to zero, but the inline extent and
    # native positions of all three items must survive in the same snapshot.
    boxes = [[0, 0, case["context"]["width"], 0]]
    x = 0
    for child in case["children"]:
        boxes.append([x, 0, child["width"], 0])
        x += child["width"]
    checks = [dict(index=i, mode="equals", key=k, value=v) for i, rect in enumerate(boxes)
              for k, v in zip(("x", "y", "width", "height"), rect, strict=True)]
    try:
        result = geometry.compare_bounds(dict(case, checks=checks), bounds)
    except ValueError as error:
        return dict(status="failed", error=str(error))
    if any(result["used_edges"]):
        return dict(status="failed", error="unexpected native box edges", actual=value)
    if result["status"] == "passed":
        result.update(comparison="zero-height native geometry and empty paint", differing_pixels=0)
    return result
