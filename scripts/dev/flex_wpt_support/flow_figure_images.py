"""Image geometry controls: adjacent replaced inlines, definite percentages and SVG ratios."""
from .position_style import dimensions, px


def _box(node):
    out, _ = dimensions(node["style"])
    if "image" in node:
        if node["children"] or node.get("text"):
            raise ValueError("nonempty replaced control")
        out.update(node["image"])
    if node["style"].get("display") == "flex":
        out["style"] += ";display:flex"
        out["flex"] = True
    if node["children"]:
        out["children"] = [_box(c) for c in node["children"]]
    return out


def _adjacent(source, ref):
    if (source["style"] != dict(ref["style"], display="flex") or
            ref["style"].keys() != {"width", "height", "border"} or not ref["children"]):
        raise ValueError("unmatched inline image wrappers")
    box = _box(ref)
    x, y = box["border_left"], box["border_top"]
    frames = [[0, 0, box["width"] + 2*x, box["height"] + 2*y]]
    for i, (child, item) in enumerate(zip(source["children"], ref["children"], strict=True)):
        style, css = child["style"], item["style"]
        if (child["tag"] != item["tag"] or child["tag"] != "img" or child["fill"] != item["fill"]
                or css.keys() != {"width", "height", "border", "background"}
                or style["background"] != css["background"] or style["border"] != css["border"]
                or i and item["separator"]):
            raise ValueError("unmatched image decoration or inter-image whitespace")
        control = box["children"][i]
        w = control["width"] + 2*control["border_left"]
        h = control["height"] + 2*control["border_top"]
        if h != box["height"] or x + w > box["width"] + box["border_left"]:
            raise ValueError("wrapping or baseline offset in inline control")
        frames.append([x, y, w, h])
        x += w
    return frames


def build(test, control):
    source, = test.roots
    target, = control.roots
    box = _box(source)
    box.update(available_width=test.available)
    if target["tag"] == "svg":
        image, = source["children"]
        if (image["style"] or target["children"] or target["style"] != {"background": image["fill"]} or
                not target["image"].get("svg_ratio_only") or not box.get("flex")):
            raise ValueError("mismatched SVG surfaces")
        viewport = target["image"]
        width = control.available
        rect = [0, 0, width, width * viewport["image_height"] / viewport["image_width"]]
        return dict(boxes=[box], expected=[rect, rect])
    if target["tag"] == "img":
        row, = source["children"]
        image, = row["children"]
        if (image["fill"] != target["fill"] or image["style"] or target["style"].keys() != {"width", "height"}
                or source["style"].keys() != {"height"} or not box["children"][0]["flex"]):
            raise ValueError("unmatched percentage image")
        box.update(flow_root=True, block_host=True, width=test.available, quirks=True)
        return dict(boxes=[box], expected=[[0, 0, px(target["style"]["width"]), px(target["style"]["height"])]],
                    first=2)
    return dict(boxes=[box], expected=_adjacent(source, target))
