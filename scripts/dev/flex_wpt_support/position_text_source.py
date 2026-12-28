"""Original tree brushes, plus unpositioned source glyphs and retained history."""
from . import relayout_requests, self_ink_source


def requests(case, request):
    if case["comparison"] == "positioned-scroll-reflow":
        change, = relayout_requests.requests(case, request)
        return ["position history " + str(case["indices"]["root"]) + " " + change.removeprefix("relayout ")]
    tree, *others = case["boxes"]
    items = []
    for node, brush in zip(self_ink_source._nodes(tree), case["position_items"], strict=True):
        # Out-of-flow words still paint. Only normal-flow runs also need
        # isolated masks for the reference document.
        hidden = node.get("absolute") or case["comparison"] == "empty-positioned-viewport"
        items.append(dict(brush, text="") if hidden else brush)
    body = dict(boxes=[tree], surface=dict(self=[items]))
    scene, *words = self_ink_source.requests(body, request)
    # Only the separate layout-only query needs the other document's tree.
    # No control brushes, prescribed coordinates or verdicts reach the host.
    return [scene, *map(request, others), *words]
