"""Inert authored SVG resources and their original (unresolved) Flex box trees."""
from . import self_ink_source
from .panel_colors import color


def _resource(doc, icon):
    image = icon["image"]
    size = [image["image_width"], image["image_height"]]
    asset = dict(rgb=None, size=size)
    if icon["tag"] == "img":
        return dict(asset, kind="rect", viewbox=[0, 0, *size], fill=icon["fill"])
    shape = icon["shape"]
    fill = color(icon["style"]["fill"])
    if shape == "symbol":
        s = doc.resource
        return dict(asset, kind="symbol", name=s["id"], viewbox=list(map(int, s["viewbox"].split())),
                    path=s["path"], fill=fill)
    return dict(asset, kind="path", path=shape, fill=fill)


def describe(doc):
    panels = []
    for root in doc.roots:
        button = root["attrs"]["class"] == "btn"
        node = root
        items = []
        while node["children"]:
            items.append(dict(fill=None, edge=None))
            node = node["children"][0]
        items.append(dict(fill=None, edge=None, resource=_resource(doc, node)))
        if button:
            items[0]["edge"] = [1, "solid", 0x888888]
            items.append(dict(fill=None, edge=None, label=root["children"][1]["text"]))
        else:
            items = items[1:]
        panels.append(dict(items=items, wrapper=not button, border=0x888888))
    return panels


def _xml(asset):
    fill = f"#{asset['fill']:06x}"
    if asset["kind"] == "path":
        return f"><path fill='{fill}' d='{asset['path']}'/></svg>"
    view = " ".join(map(str, asset["viewbox"]))
    if asset["kind"] == "rect":
        w, h = asset["size"]
        return f"viewBox='{view}'><rect width='{w}' height='{h}' fill='{fill}'/></svg>"
    name = asset["name"]
    return (f"fill='{fill}'><symbol id='{name}' viewBox='{view}'><path d='{asset['path']}'/></symbol>"
            f"<use xlink:href='#{name}'/></svg>")


def requests(case, request):
    panels = case["surface"]["replaced"]
    roots, probe = case["boxes"][:-1], case["boxes"][-1]
    prior = case.get("before", [None]*len(case["boxes"]))
    lines = []
    for tree, first, panel in zip(roots, prior[:-1], panels, strict=True):
        items = panel["items"]
        asset, = [item["resource"] for item in items if "resource" in item]
        root_tag = "<svg xmlns='http://www.w3.org/2000/svg' xmlns:xlink='http://www.w3.org/1999/xlink' "
        xml = root_tag + _xml(asset)
        fields = ["panel replaced svg", str(int(first is not None)), xml.encode("ascii").hex()]
        for root in ([first, tree] if first is not None else [tree]):
            if not panel["wrapper"]:
                root = dict(root, border_ink=items[0]["edge"][2])
            fields.append(request(root).removeprefix("layout "))
        if panel["wrapper"]:
            fields.append(str(panel["border"]))
        else:
            fields.append(self_ink_source._word(probe, items[-1]["label"], request).removeprefix("panel glyph "))
        lines.append(" ".join(fields))
    return [*lines, request(probe)]
