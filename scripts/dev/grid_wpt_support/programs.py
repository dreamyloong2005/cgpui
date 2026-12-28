"""Dispatch reviewed WPT program translations without executing arbitrary scripts."""
from . import alignment_harness, animation, definitions, harness, inheritance, parsing
from . import parsing_lanes, relayout, sizing_probes, table_items


def extract(path, name, row):
    from . import lanes_scroll, lanes_subgrid, lanes_viewport
    if name in lanes_scroll.DIGESTS:
        return lanes_scroll.cases(path, name)
    if name in lanes_viewport.DIGESTS:
        return lanes_viewport.cases(path, name)
    if name.startswith(lanes_subgrid.FOLDER) and row["type"] == "testharness":
        return lanes_subgrid.cases(path)
    if name == table_items.STATIC:
        return table_items.cases(path)
    if name == "inheritance.html":
        return inheritance.cases(path)
    if name in relayout.DIGESTS:
        return relayout.cases(path, name)
    if name in sizing_probes.DIGESTS:
        return sizing_probes.cases(path, name)
    if name.startswith("grid-lanes/track-sizing/auto-repeat/") and row["type"] == "testharness":
        from . import lanes_harness
        return lanes_harness.cases(path, name)
    if name.startswith("grid-lanes/items/") and row["type"] == "testharness":
        from . import lanes_items
        return lanes_items.cases(path, name)
    if name.startswith("grid-lanes/tentative/parsing/") and path.parent.name in (
            "parsing", "grid-subgridded-to-grid-lanes"):
        if path.name in parsing_lanes.DIGESTS:
            return parsing_lanes.cases(path)
        if row["type"] == "testharness":
            return parsing.cases(path)
    if name.startswith("parsing/") or name == "grid-lanes/grid-lanes-grid-template-columns-computed-withcontent.html":
        return parsing.cases(path)
    if name.startswith(("animation/", "grid-lanes/animation/")):
        return animation.cases(path)
    if row["type"] == "testharness" and alignment_harness.matches(path):
        return alignment_harness.cases(path)
    if row["type"] in ("testharness", "unclassified", "visual") and harness.matches(path):
        return harness.cases(path)
    if row["type"] == "testharness" and definitions.matches(path):
        return definitions.cases(path)
    return []
