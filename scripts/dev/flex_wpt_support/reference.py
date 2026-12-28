"""Reference dispatch. Only test-side geometry requests reach CGPUI."""
from . import reference_align_content, reference_collapse, reference_content, reference_images, reference_nested
from . import reference_order, reference_replaced, reference_rows, reference_sizing, reference_solid, reference_text_panels
from . import reference_baseline, reference_min, reference_min_resources, reference_overflow, reference_self
from . import reference_classic, reference_classic_blank, reference_gutters, reference_paint_panels, reference_runs
from . import reference_strips, reference_tiles, reference_wrap, reference_writing, reference_writing_blocks
from .flows_rgb import compare as compare_nested
from .position_pixels import compare as compare_boxes
from .reference_pixels import compare as compare_rgb
from .reference_replaced_flow import compare as compare_replaced

__all__ = ["collect", "compare"]

def collect(path, row, browser=None):
    if row["type"] != "reftest" or len(row["references"]) != 1 or len(row["urls"]) != 1:
        return []
    ref, relation = row["references"][0]
    if relation != "==":
        return []
    for adapter in (reference_align_content, reference_order, reference_replaced, reference_runs, reference_text_panels,
                    reference_self, reference_baseline, reference_min, reference_classic, reference_classic_blank):
        if adapter.TARGET.fullmatch(path.name):
            return adapter.collect(path, row, ref, browser)
    for adapter in (reference_collapse, reference_content, reference_gutters, reference_images,
                    reference_nested, reference_overflow, reference_paint_panels,
                    reference_sizing, reference_strips, reference_wrap, reference_writing, reference_writing_blocks):
        if adapter.TARGET.fullmatch(path.name):
            return adapter.collect(path, row, ref)
    if path.name.startswith("flexbox_") and ref.startswith("/css/css-flexbox/flexbox_"):
        return reference_rows.collect(path, row, ref, browser)
    if reference_tiles.TARGETS.fullmatch(ref):
        return reference_tiles.collect(path, row, ref, browser)
    return reference_solid.collect(path, row, ref, relation)


def compare(case, results):
    handlers = {"exported-inline-baselines": reference_baseline.compare, "text-panel-controls": reference_text_panels.compare,
                "generated-run-controls": reference_runs.compare,
                "classic-row-geometry": reference_classic.compare,
                "classic-inline-run": reference_classic.compare,
                "self-alignment-border-boxes": reference_self.compare,
                "snapped-replaced-edges": compare_replaced, "snapped-item-edges": compare_replaced,
                "indefinite-height-label": reference_min_resources.compare,
                "nested-solid-rgb": compare_nested, "wrap-border-boxes": reference_wrap.compare}
    if handler := handlers.get(case["comparison"]):
        return handler(case, results)
    if case["comparison"] in ("strip-border-boxes", "replaced-border-boxes", "sizing-border-boxes",
                              "nested-block-border-boxes", "strut-border-boxes", "content-basis-boxes"):
        return reference_strips.compare(case, results)
    if case["comparison"] == "intrinsic-label-border-boxes":
        return reference_rows.compare(case, results)
    if case["comparison"] == "fixed-control-border-boxes":
        return compare_boxes(case, results)
    return compare_rgb(case, results)
