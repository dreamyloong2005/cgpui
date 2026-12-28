"""An unpositioned Flex host and absolutely positioned siblings share a stack."""
from .flow_stack_source import leaf, rect
from .position_style import px


def siblings(test, target):
    boxes, layers, expected, images = [], [], [], []
    for subject, other in zip(test.roots, target.roots, strict=True):
        flex, *overlays = subject["children"]
        if (subject["style"] != {"position": "relative"} or flex["style"] != {"display": "flex"} or
                other["style"].get("position") != "relative" or other["style"].keys() - {"position", "top"}):
            raise ValueError("unmatched positioning host")
        items, style = zip(*(leaf(item) for item in flex["children"]))
        detached, ink = zip(*(leaf(item) for item in overlays))
        if not all(q.get("absolute") for q in detached):
            raise ValueError("expected absolute overlays")
        row = dict(flex=True, children=list(items))
        boxes.append(dict(available_width=test.available, relative_container=True, children=[row, *detached]))
        layers.append([dict(fill=None), dict(fill=None), *style, *ink])
        top = px(other["style"].get("top", "0"))
        def level(n):
            return int(n["style"]["z-index"])
        picture = []
        for node in sorted(other["children"], key=level):
            s = node["style"]
            if s["position"] != "absolute" or node["children"] or node.get("text"):
                raise ValueError("expected positioned reference leaves")
            x, y, w, h, color = rect(s)
            expected.append([x, top+y, w, h, color])
            if node["tag"] == "img":
                picture.append([x, y, w, h])
        images.append(picture)
    return dict(kind="stack", mode="siblings", comparison="native-shared-stacking-rgb",
                boxes=boxes, layers=layers, expected=expected, images=images)
