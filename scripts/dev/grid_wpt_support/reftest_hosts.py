"""Non-Grid outer formatting contexts for inert reftest diagrams."""
from . import backdrop, content_flow, descendant_image, diagram, flex_diagrams, held_diagrams, lanes_frames
from . import grid_model_paint, item_panels, replaced_paint


def target(ref, styles, first, flush):
    if styles[first].get("display") == "flex":
        return flex_diagrams.request(ref, styles, first, flush)
    return diagram.request(ref, styles, first, flush=flush)


def request(test, styles, start, flush, lanes):
    if not lanes and test[0].get("item_panel"):
        return item_panels.request(test, styles, start, flush)
    if image := replaced_paint.request(test, styles, start, flush, lanes):
        return image, []
    if not lanes and content_flow.matches(test, styles, start):
        return content_flow.request(test, styles, start, flush)
    if not lanes and descendant_image.matches(test, styles, start):
        return descendant_image.request(test, styles, start, flush), []
    if not lanes and grid_model_paint.matches(styles, start):
        return grid_model_paint.request(test, styles, start, flush)
    test, styles, start, layers = backdrop.peel(test, styles, start)
    if lanes:
        result, under = lanes_frames.request(test, styles, start, flush)
        layers.extend(under)
    elif styles[start].get("display") == "flex":
        result = flex_diagrams.request(test, styles, start, flush)
    elif held_diagrams.plain(test, styles, start):
        result = diagram.request(test, styles, start+1, flush=flush, parent=styles[start])
    else:
        result = diagram.request(test, styles, start, flush=flush)
    return result, layers
