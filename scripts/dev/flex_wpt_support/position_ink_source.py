"""Encode authored tree styles, including an optional negative-z sibling."""
from . import relayout_requests


def styles(case):
    mode = case["comparison"]
    if mode == "caption-relative-solid-rgb":
        for panel in case["layers"]:
            yield panel["colors"]
    elif mode == "fixed-control-border-boxes":
        for group in case["signature"]:
            for panel in group:
                yield panel["colors"]
    elif mode == "outer-cb-border-boxes":
        for _, _, outer, flex, opacity, _ in case["signature"]:
            parent, item = flex["colors"]
            yield [outer, parent, dict(item, opacity=opacity)]
    else:
        raise ValueError("unknown positioned paint")


def _fields(paints):
    for paint in paints:
        yield paint["fill"] if paint["fill"] is not None else -1
        strokes = {value for _, _, value in paint["borders"].values()}
        if len(strokes) > 1 or None in strokes:
            raise ValueError("unsupported positioned stroke colors")
        yield next(iter(strokes), -1)
        yield paint.get("opacity", 1)


def requests(case, request):
    if case.get("during"):
        raise ValueError("unsupported intermediate positioning update")
    if case["comparison"] == "positioned-scroll-reflow" or "position_items" in case:
        from . import position_text_source
        return position_text_source.requests(case, request)
    trees = relayout_requests.requests(case, request) if "before" in case else [request(b) for b in case["boxes"]]
    batch = []
    for i, (tree, paints) in enumerate(zip(trees, styles(case), strict=True)):
        backdrop = [] if i else case.get("backdrop", [])
        fields = [*_fields(paints), len(backdrop)]
        for x, y, width, height, fill in backdrop:
            if x or y:
                raise ValueError("non-origin underlay")
            fields.extend([width, height, fill])
        batch.append("position " + tree + " " + " ".join(map(str, fields)))
    return batch
