"""Choose an inert document reader before running the CSS cascade."""
from . import abspos_changes, abspos_static, item_panels, lanes_invalidation, paused_tracks, ratio_frames, subgrid_templates
from . import external_hosts, images, lanes_containment_resize, lanes_diagram, reftest_edges, reftest_resize
from . import image_changes, image_margin, lanes_resize, position_updates, track_diagrams, vector_images
from . import lanes_canvas, lanes_position, lanes_repeat, lanes_repeat_scroll, lanes_visual_source, scrolled_grid
from . import lanes_baseline_query, lanes_in_grid, lanes_placement, lanes_placement_text, lanes_placement_strips
from . import lanes_alignment_content, lanes_alignment_controls, lanes_track_images, lanes_track_panels
from . import lanes_overflow_source, lanes_roots, lanes_shared_sizes
from . import lanes_order, lanes_nested_scroll


def source(path, grid):
    from .reftest_header import DiagramFixture, stylesheet
    fixture = DiagramFixture(path, grid)
    if fixture.executable or fixture.loose_text or fixture.stack:
        raise ValueError("scripted or incomplete diagram tree")
    for attrs in fixture.document_attrs.values():
        if attrs.keys() & {"style", "class", "dir", "hidden", "id"}:
            raise ValueError("styled document wrapper")
    css = stylesheet(fixture.css)
    css, assets = images.replace(fixture, css)
    return dict(selector="*", css=css, nodes=fixture.nodes, images=assets, check_wrapper=True)


def fixture_input(path, grid, lanes):
    reader = source
    if not lanes and item_panels.PATH.fullmatch(path):
        reader = item_panels.source
    elif not lanes and subgrid_templates.PATH.fullmatch(path) and "<template" in (grid / path).read_text(encoding="utf-8"):
        reader = subgrid_templates.source
    elif lanes and subgrid_templates.LANE.fullmatch(path):
        reader = subgrid_templates.source
    elif not lanes and path == ratio_frames.DYNAMIC:
        reader = ratio_frames.source
    elif not lanes and path in abspos_changes.HASHES:
        reader = abspos_changes.source
    elif not lanes and abspos_static.PATH.fullmatch(path):
        reader = abspos_static.source
    elif not lanes and path in scrolled_grid.REVIEWED:
        reader = scrolled_grid.source
    elif track_diagrams.matches(path):
        reader = track_diagrams.source
    elif lanes and path == lanes_shared_sizes.HEIGHT:
        reader = lanes_shared_sizes.source
    elif lanes and path in lanes_invalidation.DIGESTS:
        reader = lanes_invalidation.source
    elif lanes and path in lanes_in_grid.UPDATES:
        reader = lanes_in_grid.source
    elif lanes and path.startswith(lanes_position.PREFIX):
        reader = lanes_position.source
    elif lanes and path.removeprefix(lanes_overflow_source.PREFIX) in lanes_overflow_source.PINS:
        reader = lanes_overflow_source.source
    elif lanes and path in lanes_order.PINS:
        reader = lanes_order.source
    elif lanes and path in lanes_nested_scroll.PINS:
        reader = lanes_nested_scroll.source
    elif lanes and path.replace("-ref.html", ".html") in (lanes_roots.PANELS, lanes_roots.SVG):
        reader = lanes_roots.source
    elif lanes and lanes_alignment_content.PATH.fullmatch(path.replace("-ref.html", ".html")):
        reader = lanes_alignment_content.source
    elif lanes and lanes_alignment_controls.PATH.fullmatch(path.replace("-ref.html", ".html")):
        reader = lanes_alignment_controls.source
    elif lanes and lanes_track_images.PATH.fullmatch(path.replace("-ref.html", ".html")):
        reader = lanes_track_images.source
    elif lanes and (path.replace("-ref.html", ".html") == lanes_track_panels.RESIZE or
                    lanes_track_panels.CUSTOM.fullmatch(path.replace("-ref.html", ".html"))):
        reader = lanes_track_panels.source
    elif lanes and path.replace("-ref.html", ".html") == lanes_placement.NO_SOURCE:
        reader = lanes_placement.source
    elif lanes and lanes_placement_strips.PATH.fullmatch(path.replace("-ref.html", ".html")):
        reader = lanes_placement_strips.source
    elif lanes and path in lanes_placement_text.HASHES:
        reader = lanes_placement_text.source
    elif paused_tracks.PATH.fullmatch(path):
        reader = paused_tracks.source
    elif lanes and lanes_visual_source.PATH.fullmatch(path):
        reader = lanes_visual_source.source
    elif lanes and lanes_canvas.PATH.fullmatch(path):
        reader = lanes_canvas.source
    elif lanes and path.startswith("grid-lanes/baseline/") and "@container" in (grid / path).read_text(encoding="utf-8"):
        reader = lanes_baseline_query.source
    elif lanes and lanes_repeat.PATH.fullmatch(path):
        reader = lanes_repeat.source
    elif lanes and lanes_repeat_scroll.PATH.fullmatch(path) and "<script" in (grid / path).read_text(encoding="utf-8"):
        reader = lanes_repeat_scroll.source
    elif not lanes and path in image_changes.NAMES:
        reader = image_changes.source
    elif not lanes and path in (image_margin.NAME, image_margin.REF):
        reader = image_margin.source
    elif not lanes and vector_images.PATH.fullmatch(path):
        reader = vector_images.source
    elif not lanes and position_updates.PATH.fullmatch(path):
        reader = position_updates.source
    elif not lanes and path == external_hosts.BREAK:
        reader = external_hosts.source
    elif lanes and path == lanes_containment_resize.NAME:
        reader = lanes_containment_resize.source
    elif lanes and lanes_resize.PATH.fullmatch(path) and "<script" in (grid / path).read_text(encoding="utf-8"):
        reader = lanes_resize.source
    elif reftest_edges.PATH.fullmatch(path):
        reader = reftest_edges.source
    elif reftest_resize.SUBGRID.fullmatch(path) or reftest_resize.REPEAT.fullmatch(path):
        reader = reftest_resize.source
    fixture = dict(reader(grid / path, grid), lanes=lanes)
    if lanes:
        lanes_diagram.verify_css(fixture)
        if lanes_in_grid.PATH.fullmatch(path):
            fixture["outlines"] = True
    return fixture
