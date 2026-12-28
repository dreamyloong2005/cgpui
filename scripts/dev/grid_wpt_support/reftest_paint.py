"""Strict native drawing and frame comparisons for WPT reftests."""
import math
from . import protocol
from . import baseline_panels, gutter_panels, item_buttons, item_frames, item_scroll_panels, shrinkwrap
from . import counter_frames, inline_strips, model_button, model_empty, model_stale, paged_grid

from . import baseline_diagrams, float_diagrams, glyph_paint, image_raster, pixels, sampling, stacked_diagrams
from . import lanes_alignment_paint, lanes_bitmap, lanes_blank, lanes_diagram, lanes_scrollport, lanes_series
from . import grid_panels, image_margin, table_paint, track_frames, vector_images, stretch_controls
from . import lanes_canvas, lanes_contained_paint, lanes_quirks, lanes_repeat, lanes_visual_paint, scroll_paint
from . import lanes_position, lanes_repeat_panels, lanes_repeat_scroll, lanes_baseline_panels
from . import lanes_overflow, lanes_nested_scroll


def paint(value):
    raw = list(map(float, value.split()))
    if len(raw) % 7 or not all(map(math.isfinite, raw)):
        raise ValueError("invalid native paint result")
    return [raw[i:i+7] for i in range(0, len(raw), 7)]


def compare(case, value, references=()):
    if case.get("property") == "model-stale":
        return model_stale.compare(case, value, references)
    if case.get("property") == "model-nested-image":
        return lanes_bitmap.compare(case, value, references)
    if case.get("property") == "definition-log":
        from . import definition_programs
        return definition_programs.compare(case, value, references, compare)
    if case.get("named_panel"):
        from .lanes_names import compare as compare_names
        return compare_names(case, value, references)
    if case.get("property") == "item-buttons":
        return item_buttons.compare(case, value, references)
    if case.get("subgrid_baseline"):
        from . import subgrid_baselines
        return subgrid_baselines.compare(value, references)
    if case.get("property") == "item-scroll":
        return item_scroll_panels.compare(case, value, references)
    if case.get("property") == "model-empty":
        return model_empty.compare(case, value, references)
    if case.get("property") == "model-button":
        return model_button.compare(case, value, references)
    if case.get("property") == "grid-outlines":
        from .shared_lane_matrix import compare as compare_matrix
        return compare_matrix(case, value, references, paint)
    if case.get("property") == "item-space":
        return item_frames.compare_spaces(case, value, references)
    if case.get("property") == "lane-position":
        return lanes_position.compare(case, value, references)
    if case.get("property") == "baseline-columns":
        return baseline_panels.compare_columns(case, value, references, paint)
    if case.get("property") == "inline-strips":
        return inline_strips.compare(case, value, references)
    if case.get("property") in ("lane-baseline", "alignment-container"):
        return lanes_baseline_panels.compare(case, value, references, paint)
    if case.get("property") == "shrink-floats":
        return shrinkwrap.compare(case, value, references, paint)
    if case.get("property") == "print-grid":
        return paged_grid.compare(case, value, references)
    if case.get("property") == "gutter-panel":
        return gutter_panels.compare(case, value, references)
    if case.get("property") == "counter-frames":
        return counter_frames.compare(case, value, references)
    if case.get("property") == "abspos-insert":
        # Both glyph runs are transparent: retain the anonymous label's
        # native metrics, but require exactly the two visible backgrounds.
        actual = paint(value)
        if len(actual) != 2 or actual != case["expected_rectangles"]:
            return dict(status="failed", error="different sibling backgrounds", actual=actual)
        return dict(status="passed", comparison="exact sibling paint", actual=actual, differing_pixels=0)
    if case.get("property", "").startswith("grid-scroll-"):
        return scroll_paint.compare(case, value, references)
    if case.get("intrinsic_gallery"):
        return lanes_visual_paint.compare(case, value, references)
    if case.get("repeat_panel"):
        return lanes_repeat_panels.compare(case, value, references, paint)
    if case.get("alignment_frame"):
        return lanes_alignment_paint.compare(case, value, references, compare)
    if case.get("property") == "lane-frame":
        return lanes_series.compare(case, value, references, compare)
    special = {"lane-canvas": lanes_canvas, "lane-quirks": lanes_quirks, "lane-scrollport": lanes_scrollport,
               "alignment-control": stretch_controls,
               "lane-overflow": lanes_overflow, "lane-nested-scroll": lanes_nested_scroll,
               "lane-page-scroll": lanes_repeat_scroll, "lane-repeat": lanes_repeat,
               "contained-panel": lanes_contained_paint,
               "table-item": table_paint, "grid-panel": grid_panels, "alignment-line": grid_panels,
               "vector-image": vector_images, "image-margin": image_margin,
               "track-frame": track_frames, "lane-bitmap": lanes_bitmap, "lane-blank": lanes_blank}
    if handler := special.get(case.get("property")):
        return handler.compare(case, value, references)
    if glyph_paint.has_labels(case) or glyph_paint.has_labels(case.get("reference_case", {})):
        return glyph_paint.compare(case, value, references)
    commands = paint(value)
    if case.get("property") == "image-alpha" and len(commands) != 1:
        return dict(status="failed", error="expected only the opaque Grid background", actual=commands)
    if "baseline_tile" in case:
        return baseline_diagrams.compare(case, commands)
    try:
        actual = case.get("backdrop", []) + image_raster.expand(case, commands)
    except ValueError as error:
        return dict(status="failed", error=str(error))
    tile = any(k in case for k in ("float_tile", "positioned_tile", "held_tile"))
    if tile and not (commands and float_diagrams.contained(actual)):
        return dict(status="failed", actual=actual, error="missing or clipped tile paint")
    if "reference_case" in case:
        if len(references) != 1 or references[0][0] != "ok":
            return dict(status="failed", error=f"bad paint reference: {references}")
        try:
            target = case["reference_case"]
            reference_paint = image_raster.expand(target, paint(references[0][1]))
            if not reference_paint:
                return dict(status="failed", error="empty native reference paint")
            expected = target.get("backdrop", []) + reference_paint
        except ValueError as error:
            return dict(status="failed", error=f"bad reference: {error}")
    else:
        expected = case["expected_rectangles"]
    if tile and not float_diagrams.contained(expected):
        return dict(status="failed", actual=actual, error="reference outside comparison tile")
    try:
        if "stack_tile" in case:
            return stacked_diagrams.compare(case, actual, expected)
        if tile:
            return float_diagrams.compare(actual, expected)
        target = case.get("reference_case")
        golden = sampling.coverage(target, expected) if target else expected
        if not pixels.compare([], golden)["differing_pixels"]:
            if target:
                return dict(status="failed", error="empty native reference paint")
            raise ValueError("empty expected diagram")
        covered = sampling.coverage(case, actual)
        result = dict(pixels.compare(covered, golden), actual=actual, expected_rectangles=expected)
        if covered is not actual or golden is not expected:
            result.update(sampling="1x solid rectangles, pixel centers", coverage=covered)
            if golden is not expected:
                result["reference_coverage"] = golden
        return result
    except ValueError as error:
        if not str(error).startswith("fractional paint"):
            raise
        # No need to choose a rounding convention if distinct native
        # queries emitted exactly the same ordered commands at float precision.
        if (str(error) in ("fractional paint edge near a pixel center", "fractional paint size",
                           "fractional paint coordinate") and
                case.get("context", {}).get("grid_profile") == 1 and case.get("reference_case") and
                references[0][1] == value and actual == expected and lanes_diagram.visible(expected) and
                protocol.request(0, case) != protocol.request(0, case["reference_case"])):
            # A border disables center sampling. Validate all commands,
            # including those after the first fractional edge, before
            # comparing the original, unquantized streams.
            sampling.validate(expected)
            return dict(status="passed", comparison="identical native paint commands",
                        actual=actual, expected_rectangles=expected, differing_pixels=0)
        if (str(error) == "fractional paint edge near a pixel center" and
                case.get("context", {}).get("grid_profile") == 1 and case.get("reference_case") and
                protocol.request(0, case) != protocol.request(0, case["reference_case"]) and
                all(not r.get("images") and not r.get("backdrop") for r in (case, case["reference_case"]))):
            if result := lanes_visual_paint.half_cells(actual, expected):
                return result
        return dict(status="unsupported", actual=actual, reason=str(error))
