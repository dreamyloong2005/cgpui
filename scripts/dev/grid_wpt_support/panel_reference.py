"""Fixed block and single-line flex controls for adjacent Grid panels."""
from . import reference


def fixed(nodes, styles):
    root = styles[0]
    fields = {"width", "height", "background-color", "selected"}
    if root.get("display") == "flex":
        if root.keys() - fields - {"display"}:
            raise ValueError("unsupported panel flex reference")
        paint = reference.frame(root, 0, 0, reference.length(root.get("width", "")),
                                reference.length(root.get("height", "")), [0]*4)
        x = 0
        for node, child in zip(nodes[1:], styles[1:], strict=True):
            if (child.keys() - fields - {"flex-shrink"} or child.get("flex-shrink") != "0" or
                    node["parent"] != 0 or node["tag"] != "div"):
                raise ValueError("expected a single row of inflexible items")
            w, h = (reference.length(child.get(k, "")) for k in ("width", "height"))
            paint.extend(reference.frame(child, x, 0, w, h, [0]*4))
            x += w
        return reference.length(root["height"]), paint
    if root.keys() - fields - reference.BORDER - {"position"}:
        raise ValueError("expected fixed block panel reference")
    # Intrinsic reference size comes from a single fixed in-flow child.
    style = dict(root)
    if "height" not in root or root.get("width") == "min-content":
        direct = [s for n, s in zip(nodes[1:], styles[1:]) if n["parent"] == 0 and "position" not in s]
        if len(direct) != 1 or direct[0].keys() - fields or any(n["parent"] != 0 for n in nodes[1:]):
            raise ValueError("unknown reference intrinsic size")
        style.setdefault("height", direct[0].get("height", ""))
        if root.get("width") == "min-content":
            style["width"] = direct[0].get("width", "")
    dy = sum(reference.length(style.get("border-"+d+"-width", "0px")) for d in ("top", "bottom"))
    return reference.length(style["height"])+dy, reference.rectangles(nodes, [style, *styles[1:]])
