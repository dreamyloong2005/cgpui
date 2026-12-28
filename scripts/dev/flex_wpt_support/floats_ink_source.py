"""Decorate the original normal-flow tree and measure unpositioned words."""
from . import self_ink_source
from .classic_ink_source import brush
from .position_style import px


def item(node):
    css = dict(node["style"])
    thickness = 0
    if "border" in css:
        size, pattern, color = css.pop("border").split()
        if (pattern, color) != ("solid", "transparent"):
            raise ValueError("unsupported float edge")
        thickness = px(size)
    return dict(brush(dict(style=css)), text=node.get("text", ""), widths=[thickness]*4)


def describe(roots):
    items = [dict(fill=-1, edge=-1)]  # unpainted body
    for node in roots:
        own = item(node)
        items.append(own)
        if own["text"] and node["style"].get("display") in ("flex", "inline-flex"):
            items.append(dict(fill=-1, edge=-1, text=own.pop("text")))
        items.extend(map(item, node["children"]))
    return items


def requests(case, request):
    panels = case["surface"]["floats"]
    if case["comparison"] != "float-viewport":
        # Flex places border boxes, so label wrapping must not subtract
        # the outer margins again as a margin-box text fixture would.
        return self_ink_source.requests(dict(boxes=case["boxes"], surface=dict(self=panels)), request)
    # Here append_text owns the anonymous glyphs. Use its native paint
    # rather than adding a second text layer or probing a blank control.
    body, probe = case["boxes"]
    box, = body["children"]
    label, = box["children"]
    ((_, host, _),) = panels
    if not label.get("text_anonymous") or not probe.get("measure_text"):
        raise ValueError("missing anonymous float text")
    tree = dict(body, children=[dict(box, image_background=host["fill"])])
    return ["panel generated " + request(tree).removeprefix("layout "), request(probe)]
