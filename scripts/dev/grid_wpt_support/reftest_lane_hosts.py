"""Viewport-sensitive hosts which must run before generic panel matching."""
from . import lanes_alignment_padded, lanes_position, lanes_placement, lanes_shared_sizes
from . import lanes_canvas, lanes_contained_panels, lanes_repeat, lanes_visual
from . import lanes_repeat_panels, lanes_repeat_scroll, lanes_baseline_panels
from .reftest_build import build
from .reftest_header import caption


def dispatch(name, ref, inputs, styles, wrappers, flush, padding, args, lanes):
    if "canvas_resize" in inputs[name] or "canvas_resize" in inputs[ref]:
        if flush[name] is not False or name in padding or ref in padding:
            raise ValueError("unexpected canvas viewport")
        return [lanes_canvas.pair(*args, inputs[name].get("canvas_resize"),
                                   inputs[ref].get("canvas_resize"))]
    elif inputs[name].get("intrinsic_gallery") or inputs[ref].get("intrinsic_gallery"):
        if not (inputs[name].get("intrinsic_gallery") and inputs[ref].get("intrinsic_gallery")):
            raise ValueError("unpaired intrinsic visual gallery")
        return lanes_visual.requests(*args)
    elif inputs[name].get("repeat_scroll") or inputs[ref].get("repeat_scroll"):
        if (not inputs[name].get("repeat_scroll") or not inputs[ref].get("repeat_scroll") or
                flush[name] is not False or name in padding or ref in padding):
            raise ValueError("unpaired repeat scroll or unexpected document margins")
        return [lanes_repeat_scroll.pair(*args)]
    elif lanes and lanes_placement.matches(name):
        if name in padding or ref in padding or wrappers[name] != wrappers[ref]:
            raise ValueError("different lane placement hosts")
        return lanes_placement.requests(*args, name, wrappers[name], flush[name])
    elif lanes and name.startswith(lanes_position.PREFIX):
        if flush[name] is not False or name in padding or ref in padding or wrappers[name] != wrappers[ref]:
            raise ValueError("different lane positioning hosts")
        return lanes_position.requests(*args, name)
    elif lanes and name.startswith(lanes_baseline_panels.PREFIXES):
        flush_item = lanes_baseline_panels.flush(name)
        if flush[name] is not flush_item or wrappers[name] != wrappers[ref] or name in padding or ref in padding:
            raise ValueError("different lane baseline wrappers")
        return lanes_baseline_panels.requests(inputs[name], styles[name], inputs[ref], styles[ref], ref)
    elif lanes and lanes_repeat_panels.PATH.fullmatch(name):
        if flush[name] is not False or name in padding or ref in padding:
            raise ValueError("unexpected repeat panel viewport")
        return lanes_repeat_panels.requests(*args)
    elif "repeat_change" in inputs[name]:
        if flush[name] is not False or name in padding or ref in padding:
            raise ValueError("unexpected auto-repeat host")
        return [lanes_repeat.request(*args, inputs[name]["repeat_change"])]
    elif lanes and lanes_contained_panels.PATH.fullmatch(name):
        if flush[name] is not False or name in padding or ref in padding:
            raise ValueError("unexpected contained panel viewport")
        return lanes_contained_panels.requests(*args)
    elif name in padding or ref in padding:
        static = {"selector", "css", "nodes", "images", "check_wrapper", "lanes"}
        if (padding.get(name) != padding.get(ref) or flush[name] is not False or
                any(inputs[k].keys() - static or inputs[k]["images"] for k in (name, ref))):
            raise ValueError("unsupported or mismatched padded documents")
        return lanes_alignment_padded.requests(*args, padding[name], build, caption)
    if lanes and name in (lanes_shared_sizes.HEIGHT, lanes_shared_sizes.ANONYMOUS):
        if flush[name] is not False or wrappers[name] != [{}, {}] or wrappers[name] != wrappers[ref]:
            raise ValueError("unexpected shared size viewport")
        return [lanes_shared_sizes.square(*args, inputs[name].get("descendant_height"))]
    if lanes and name == lanes_shared_sizes.ARTICLES:
        if wrappers[name] != wrappers[ref] or flush[name] is not True:
            raise ValueError("unexpected shared article viewport")
        return lanes_shared_sizes.articles(*args)
    return None
