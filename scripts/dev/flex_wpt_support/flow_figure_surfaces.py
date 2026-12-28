"""Keep test brushes independent from the control's fixed block positions."""
from .position_style import dimensions


def _styles(node, doc):
    if node["tag"] == "br":
        return
    _, brush = dimensions({k: v for k, v in node["style"].items() if k in ("border", "background")})
    edges = list(brush["borders"].values())
    if edges and (len(edges) != 4 or any(edge != edges[0] for edge in edges)):
        raise ValueError("unsupported figure border")
    style = dict(fill=brush["fill"], edge=edges[0] if edges else None)
    if node["tag"] == "img":
        style["resource"] = doc.resources[node["fill"]]
    yield style
    for child in node["children"]:
        yield from _styles(child, doc)


def build(test, control):
    source = list(_styles(test.roots[-1], test))
    reference = list(_styles(control.roots[0], control))
    if len({item["resource"]["sha256"] for item in source if "resource" in item}) > 1:
        raise ValueError("figure host requires one authenticated resource")
    return dict(surface={"figure": source}, figure_control=reference)
