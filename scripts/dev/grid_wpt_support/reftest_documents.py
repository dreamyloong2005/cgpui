"""Whole-document checks which own their parser or require a special viewport."""
from . import algorithm_layout, fieldset, first_text, grid_scroll, gutter_panels, item_mutations, item_offsets
from . import item_frames, item_resizes, item_scroll_panels, lanes_blank, lanes_quirks, paged_grid, table_items
from . import model_blocks, model_button, model_display, model_empty, retained_blocks, lanes_named_panels
from . import alignment_range, alignment_synthesis, item_buttons, item_flex, item_table, stretch_controls
from . import alignment_container
from . import definition_implicit, definition_panels, definition_programs, flex_containers, placement_lines
from . import model_stale, nested_blocks, subgrid_scroll


def prepare(path, fixture, styles, lanes):
    from . import images, lanes_alignment_padded, lanes_names, lanes_placement, lanes_visual, viewport
    if styles is None:
        raise ValueError("browser lacks grid-lanes CSS cascade support")
    if lanes and path.startswith("grid-lanes/baseline/grid-lanes-grid-item-self-baseline-"):
        from . import lanes_baseline_floats
        lanes_baseline_floats.shell(styles)
    if fixture.get("intrinsic_gallery"):
        lanes_visual.shell(styles)
    if lanes and lanes_placement.matches(path.replace("-ref.html", ".html")):
        lanes_placement.document(styles, path)
    if lanes and lanes_names.PATH.fullmatch(path):
        lanes_names.shell(styles)
        lanes_named_panels.prepare(path, fixture, styles)
    inset = lanes_alignment_padded.body_padding(styles) if lanes else None
    flush = viewport.origin(styles, diagram=True)
    if not lanes and path == "grid-calc-margin.html":
        model_blocks.authored_margin(fixture, styles)
    images.attach(fixture, styles)
    return flush, inset


def document(grid, name, ref, browser, lanes):
    if not lanes and name in model_stale.SOURCES:
        return [model_stale.pair(grid, name, ref)]
    if lanes and (name == subgrid_scroll.LANE_STICKY or name in subgrid_scroll.LANE_PADDING):
        return [subgrid_scroll.pair(grid, name, ref, browser)]
    if not lanes and name in (nested_blocks.TEXT, nested_blocks.IMAGE):
        return [nested_blocks.pair(grid, name, ref)]
    if not lanes and name in item_mutations.NAMES:
        return [item_mutations.pair(grid, name, ref)]
    if name == paged_grid.PRINT:
        return paged_grid.requests(grid, ref)
    if not lanes and name in table_items.DYNAMIC:
        return [table_items.pair(grid, name, ref)]
    if not lanes and first_text.PATH.fullmatch(name):
        return [first_text.pair(grid, name, ref)]
    if name == fieldset.CONTROL:
        return fieldset.panels(grid, name, ref)
    if name in gutter_panels.NAMES:
        return gutter_panels.requests(grid, name, ref)
    if browser is None:
        raise ValueError("needs Chromium for CSS cascade; use --browser")
    if not lanes and name == alignment_range.NAME:
        return alignment_range.requests(grid, ref, browser)
    if not lanes and name == alignment_container.NAME:
        return alignment_container.requests(grid, ref, browser)
    if not lanes and name.startswith(stretch_controls.PREFIX):
        return stretch_controls.requests(grid, name, ref, browser)
    if not lanes and name in alignment_synthesis.SOURCES:
        return alignment_synthesis.requests(grid, name, ref, browser)
    if not lanes and name in retained_blocks.SOURCES:
        return [retained_blocks.pair(grid, name, ref, browser)]
    if not lanes and name == definition_implicit.NAME:
        return definition_implicit.requests(grid, ref, browser)
    if not lanes and name in flex_containers.NAMES:
        return [flex_containers.pair(grid, name, ref, browser)]
    if not lanes and name in definition_programs.NAMES:
        return [definition_programs.pair(grid, name, ref, browser)]
    if not lanes and name in (placement_lines.OFFSET, placement_lines.MUTATION):
        return placement_lines.requests(grid, name, ref, browser)
    if not lanes and name in (definition_panels.FIT, definition_panels.NESTED):
        return definition_panels.requests(grid, name, ref, browser)
    if not lanes and name in item_resizes.DIGEST:
        return [item_resizes.pair(grid, name, ref, browser)]
    if not lanes and name in item_frames.NAMES:
        return [item_frames.pair(grid, name, ref, browser)]
    if not lanes and name in item_scroll_panels.NAMES:
        return item_scroll_panels.requests(grid, name, ref, browser)
    if not lanes and name == item_buttons.NAME:
        return [item_buttons.pair(grid, name, ref, browser)]
    if not lanes and name in item_table.DIGESTS:
        return [item_table.pair(grid, name, ref, browser)]
    if not lanes and name == item_flex.NAME:
        return [item_flex.pair(grid, name, ref, browser)]
    if not lanes and name in model_blocks.NAMES:
        return [model_blocks.pair(grid, name, ref, browser)]
    if not lanes and name in (*model_display.NAMES, *model_display.FRACTIONS):
        return [model_display.pair(grid, name, ref, browser)]
    if not lanes and name == model_button.NAME:
        return [model_button.pair(grid, name, ref, browser)]
    if not lanes and name == model_empty.NAME:
        return model_empty.requests(grid, ref, browser)
    if not lanes and item_offsets.PATH.fullmatch(name):
        return [item_offsets.pair(grid, name, ref, browser)]
    if (not lanes and name == "subgrid/subgrid-button.html" or
            lanes and name.startswith("grid-lanes/subgrid/grid-subgridded-to-grid-lanes/") and
            name.endswith(("/column-subgrid-button.html", "/row-subgrid-button.html"))):
        from . import subgrid_button
        return [subgrid_button.pair(grid, name, ref, browser, lanes)]
    if not lanes and name == "subgrid/subgrid-item-block-size-001.html":
        from . import subgrid_cards
        return [subgrid_cards.pair(grid, name, ref, browser)]
    if not lanes and name == "subgrid/orthogonal-writing-mode-006.html":
        from . import subgrid_panels
        return [subgrid_panels.body_pair(grid, name, ref, browser)]
    if not lanes and name.startswith("layout-algorithm/"):
        return algorithm_layout.document(grid, name, ref, browser)
    if not lanes:
        return grid_scroll.document(grid, name, ref, browser)
    if ref == lanes_blank.REF or (name == lanes_quirks.NAME and ref == lanes_quirks.REF):
        adapter = lanes_blank if ref == lanes_blank.REF else lanes_quirks
        return [adapter.pair(grid, name, browser)]
    return None
