"""Compare WPT match diagrams with CGPUI paint, without browser layout."""
import posixpath
from . import image_changes, image_margin, vector_images
from .reftest_header import caption
from . import alignment_content, baseline_panels, reftest_documents
from . import inline_end_margin, scroll_basis

from . import cascade, corpus, reftest_lane_hosts
from . import float_diagrams, held_diagrams, positioned_frames, stacked_diagrams, viewport
from . import external_hosts, grid_panels, lanes_series
from .reftest_build import build
from .reftest_sources import source, fixture_input
from . import paused_tracks, position_updates, ratio_frames
from . import counter_frames, inline_strips, lanes_invalidation, subgrid_panels
from . import abspos_frames, formatting_context, grid_scroll
from .reftest_paint import compare, paint
from . import track_frames, reftest_edges, reftest_resize, lanes_alignment
from . import lanes_in_grid, lanes_names, lanes_resize, lanes_shared_axes
from .parsing_cases import unsupported

EXTERNAL = frozenset(posixpath.relpath(name, corpus.GRID) for name in corpus.REFERENCES)


def collect(grid, files, names, browser):
    # Keep draft CSS syntax out of the Level 1/2 cascade, even when the
    # same reference file is used by fixtures from both groups.
    lanes = [n for n in names if files[n].get("level3")]
    ordinary = [n for n in names if not files[n].get("level3")]
    return (_collect(grid, files, ordinary, browser, False) |
            _collect(grid, files, lanes, browser, True))


def _collect(grid, files, names, browser, lanes):
    results, inputs, pairs = {}, {}, {}
    for name in names:
        try:
            if not files[name].get("single_match"):
                raise ValueError("expected a single local match relation")
            ref = files[name]["references"][0]
            if ref not in EXTERNAL and ref not in files:
                raise ValueError("match file outside verified source set")
            hosted = reftest_documents.document(grid, name, ref, browser, lanes)
            if hosted is not None:
                if not hosted:
                    raise ValueError("empty document adapter result")
                results[name] = hosted
                continue
            for path in (name, ref):
                if path not in inputs:
                    inputs[path] = fixture_input(path, grid, lanes)
            pairs[name] = ref
        except ValueError as error:
            results[name] = [unsupported(1, str(error))]
    if pairs:
        styles = dict(zip(inputs, cascade.computed_styles(list(inputs.values()), browser), strict=True))
        errors, flush, padding = {}, {}, {}
        wrappers = {k: v[0].get("wrapper") for k, v in styles.items() if v}
        for path in inputs:
            try:
                flush[path], inset = reftest_documents.prepare(path, inputs[path], styles[path], lanes)
                if inset:
                    padding[path] = inset
            except ValueError as error:
                errors[path] = str(error)
        for name, ref in pairs.items():
            try:
                if name in errors or ref in errors:
                    raise ValueError(errors.get(name) or errors[ref])
                if flush[name] != flush[ref]:
                    raise ValueError("different document margins")
                args = inputs[name]["nodes"], styles[name], inputs[ref]["nodes"], styles[ref], ref
                if inputs[ref].keys() & {"track_animation", "edge_changes", "resize", "track_reads", "position_mutation", "lane_edit",
                                         "image_change", "lane_update", "repeat_change", "shrink_width"}:
                    raise ValueError("dynamic reference requires native reflow")
                hosted = reftest_lane_hosts.dispatch(name, ref, inputs, styles, wrappers, flush, padding, args, lanes)
                if hosted is not None:
                    if not hosted:
                        raise ValueError("empty viewport reftest host result")
                    results[name] = hosted
                elif not lanes and ratio_frames.matches(name):
                    if wrappers[name] != [{}, {}] or wrappers[ref] != [{}, {}] or flush[name] is not False:
                        raise ValueError("unexpected shrinkwrap host")
                    results[name] = [ratio_frames.pair(*args, inputs[name].get("shrink_width"))]
                elif not lanes and abspos_frames.matches(name):
                    if wrappers[name] != wrappers[ref] or flush[name] is not False:
                        raise ValueError("different positioning hosts")
                    if abspos_frames.OUTLINE.fullmatch(name) and any("outline" in inputs[k]["css"].lower() for k in (name, ref)):
                        raise ValueError("cascaded outline overrides")
                    results[name] = abspos_frames.requests(*args, name)
                elif not lanes and grid_scroll.matches(name):
                    if wrappers[name] != wrappers[ref] or flush[name] is not False:
                        raise ValueError("different scrolling hosts")
                    results[name] = grid_scroll.requests(*args, name)
                elif not lanes and baseline_panels.PATH.fullmatch(name):
                    if flush[name] is not True or wrappers[name] != wrappers[ref]:
                        raise ValueError("unexpected baseline wrappers")
                    results[name] = baseline_panels.requests(inputs[name], styles[name], inputs[ref], styles[ref], ref)
                elif name.endswith("/independent-formatting-context.html"):
                    results[name] = formatting_context.requests(*args, flush[name], lanes)
                elif "image_margin" in inputs[name] or "image_margin" in inputs[ref]:
                    if "image_margin" not in inputs[name] or "image_margin" not in inputs[ref]:
                        raise ValueError("unpaired image margin program")
                    results[name] = [image_margin.pair(*args, flush[name])]
                elif "vector" in inputs[name] or "vector" in inputs[ref]:
                    if not inputs[name].get("vector") or not inputs[ref].get("vector"):
                        raise ValueError("unpaired vector image program")
                    results[name] = vector_images.requests(*args, inputs[name]["images"]["svg"], inputs[ref]["images"]["svg"],
                                                           (wrappers[name], wrappers[ref]))
                elif "image_change" in inputs[name]:
                    results[name] = [image_changes.request(*args, flush[name])]
                elif "position_mutation" in inputs[name]:
                    if flush[name] is not False or lanes:
                        raise ValueError("unexpected positioned reflow wrapper")
                    results[name] = [position_updates.request(*args, inputs[name]["position_mutation"], build)]
                elif not lanes and counter_frames.PATH.fullmatch(name):
                    if wrappers[name] != wrappers[ref]:
                        raise ValueError("different numbered grid wrappers")
                    results[name] = [counter_frames.request(inputs[name], styles[name], inputs[ref],
                                                           styles[ref], ref, flush[name])]
                elif not lanes and name == inline_end_margin.NAME:
                    results[name] = inline_end_margin.requests(*args, (wrappers[name], wrappers[ref]))
                elif not lanes and name == scroll_basis.NAME:
                    results[name] = [scroll_basis.pair(*args, (wrappers[name], wrappers[ref]))]
                elif not lanes and alignment_content.PATH.fullmatch(name):
                    results[name] = alignment_content.requests(inputs[name], styles[name], inputs[ref], styles[ref], ref,
                                                               flush[name], (wrappers[name], wrappers[ref]))
                elif not lanes and subgrid_panels.PATH.fullmatch(name):
                    results[name] = subgrid_panels.requests(inputs[name], styles[name], inputs[ref], styles[ref], ref,
                                                            flush[name], wrappers[name], wrappers[ref])
                elif not lanes and inline_strips.PATH.fullmatch(name):
                    results[name] = [inline_strips.pair(*args, flush[name], (wrappers[name], wrappers[ref]))]
                elif lanes and lanes_shared_axes.PATH.fullmatch(name):
                    results[name] = lanes_shared_axes.requests(*args, name, flush[name], (wrappers[name], wrappers[ref]))
                elif lanes and lanes_names.PATH.fullmatch(name):
                    results[name] = lanes_names.requests(*args, flush[name], wrappers[name], wrappers[ref], inputs[name].get("track_reads"))
                elif "track_reads" in inputs[name]:
                    if wrappers[name] != wrappers[ref]:
                        raise ValueError("different track diagram line contexts")
                    results[name] = track_frames.requests(*args, inputs[name]["track_reads"], flush[name])
                elif "track_animation" in inputs[name]:
                    results[name] = [paused_tracks.request(*args, inputs[name]["track_animation"], flush[name], lanes, build)]
                elif "lane_edit" in inputs[name]:
                    results[name] = [lanes_invalidation.request(*args, inputs[name]["lane_edit"], flush[name], build)]
                elif "lane_update" in inputs[name]:
                    results[name] = [lanes_resize.request(*args, inputs[name]["lane_update"], flush[name], build)]
                elif "resize" in inputs[name]:
                    if flush[name] is not False:
                        raise ValueError("unexpected resize document margins")
                    handler = reftest_resize.repeat if reftest_resize.REPEAT.fullmatch(name) else reftest_resize.nested
                    results[name] = [handler(*args, inputs[name]["resize"], lanes, build, caption)]
                elif "edge_changes" in inputs[name]:
                    if flush[name] is not False:
                        raise ValueError("unexpected dynamic Grid wrapper")
                    results[name] = [reftest_edges.request(*args, inputs[name]["edge_changes"], build, caption)]
                elif isinstance(flush[name], tuple):
                    results[name] = [viewport.inset_pair(*args, flush[name], lanes)]
                elif lanes and lanes_in_grid.PATH.fullmatch(name):
                    if wrappers[name] != wrappers[ref]:
                        raise ValueError("different shared lane wrappers")
                    results[name] = lanes_in_grid.requests(*args, flush[name])
                elif lanes and lanes_alignment.matches(*args[:2]):
                    results[name] = lanes_alignment.requests(*args, flush[name], build, caption)
                elif lanes:
                    results[name] = lanes_series.requests(*args, flush[name], build, caption)
                elif float_diagrams.matches(*args[:2]):
                    results[name] = float_diagrams.requests(*args)
                elif positioned_frames.matches(*args[:2]):
                    results[name] = positioned_frames.requests(*args)
                elif stacked_diagrams.matches(*args[:2]):
                    results[name] = stacked_diagrams.requests(*args, flush=flush[name])
                elif held_diagrams.matches(*args[:2]):
                    results[name] = held_diagrams.requests(*args, caption)
                elif ref in (external_hosts.QUIRKS, external_hosts.BREAK):
                    results[name] = [build(*args, flush=flush[name])]
                else:
                    results[name] = grid_panels.requests(*args, flush[name], wrappers[name], wrappers[ref], build)
            except ValueError as error:
                results[name] = [unsupported(1, str(error))]
    return results
