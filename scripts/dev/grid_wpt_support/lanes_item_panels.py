"""Grid Lanes item sizing: fixed block, percentage and intrinsic maximum panels."""
import re

from . import boxes, diagram, lanes_diagram, lanes_percentages, reference
from .parsing_cases import case
from .reftest_header import caption

PATH = re.compile(r"grid-lanes/items/(?:(?:row|column)-(?:flex-and-intrinsic-sizes|minimum-size-grid-items-001|"
                  r"item-minmax-img-00[12])|column-(?:intrinsic-maximums|flex-spanning-items|"
                  r"intrinsic-track-sizes-min-size)|row-item-percentage-sizes-00[123])\.html")
FONT = {"font-family": "monospace", "line-height": "16px", "selected": True}
FRAME = lanes_percentages.FRAME | {"grid-template-rows"}
BLOCK = {"width", "height", "selected"}


def _root(node, style, lane):
    context = boxes.root_box(style, {})
    if lane:
        lanes_diagram.options(style, context, False)
    diagram.decorate(node, style, context, True)
    return case(node["line"], "reftest", boxes.template(style), context=context,
                property="lane-position-paint" if lane else "", children=[])


def _block(node, style, content):
    """One child with a definite physical contribution on both axes."""
    w, h = boxes.px(content["width"]), boxes.px(content["height"])
    box = boxes.dimensions(style)
    box.update(min_content=w, max_content=w, line_height=h)
    if "background-color" in content:
        diagram.put_color(box, "block", reference.color(content["background-color"]))
    diagram.decorate(node, style, box, False)
    return box


def _percentage(nodes, styles, lane):
    if len(nodes) != 154 or any(n["tag"] != "div" or n["text"].strip() for n in nodes):
        raise ValueError("unexpected percentage lane gallery")
    for group in range(0, len(nodes), 22):
        if styles[group] != FONT or nodes[group]["parent"] != -1:
            raise ValueError("unexpected percentage group")
        for i in range(group+1, group+22, 3):
            root, item, content = styles[i:i+3]
            if ([n["parent"] for n in nodes[i:i+3]] != [group, i, i+1] or root.keys() - FRAME or
                    root.get("display") != ("inline-grid-lanes" if lane else "inline-grid") or
                    root.get("align-items") != "start" or root.get("justify-items") != "start" or
                    root.get("width") != "10px" or root.get("height") != "10px" or
                    root.get("margin-right") != "20px" or root.get("margin-bottom") != "20px" or
                    item.keys() - lanes_percentages.ITEM - {"selected"} or "background-color" not in item or
                    content.keys() - FONT.keys() - BLOCK - {"direction", "writing-mode"} or
                    not {"width", "height"} <= content.keys() or any(
                        item.get(k) != content.get(k) for k in ("writing-mode", "direction"))):
                raise ValueError("unexpected percentage item structure")
            frame = {k: v for k, v in root.items() if not k.startswith("margin-")}
            row = _root(nodes[i], frame, lane)
            # Preserve all (including calc) percentages in native CSS, not
            # in manually resolved content-size fields. Both trees measure
            # the fixed descendant, not a guessed resulting item rectangle.
            physical = {k: v for k, v in item.items() if k not in lanes_percentages.SIZES}
            child = _block(nodes[i+1], physical, content)
            child["declarations"] = lanes_percentages.declarations(item, fixed_width=not lane)
            if not lane and "writing-mode" in item:
                # Ordinary Grid's measurement callback takes logical
                # inline contributions. The lane API takes physical sizes.
                child.update(vertical=True, min_content=boxes.px(content["height"]),
                             max_content=boxes.px(content["height"]), line_height=boxes.px(content["width"]))
            row["children"].append(child)
            yield row


def _maximums(nodes, styles, lane):
    wrappers = [i for i, n in enumerate(nodes) if n["parent"] < 0]
    if (len(wrappers) != 3 or wrappers[0] != 0 or any(n["tag"] != "div" for n in nodes) or
            any(styles[i] != {"float": "left", "width": "200px", "selected": True} or
                nodes[i]["text"].strip() for i in wrappers)):
        raise ValueError("unexpected maximums float")
    for wrapper, end, count in zip(wrappers, [*wrappers[1:], len(nodes)], (6, 6, 3), strict=True):
        roots = [i for i in range(wrapper+1, end) if nodes[i]["parent"] == wrapper]
        if len(roots) != count or roots[0] != wrapper+1:
            raise ValueError("empty maximums gallery")
        for start, stop in zip(roots, [*roots[1:], end], strict=True):
            css = [dict(s) for s in styles[start:stop]]
            root = css[0]
            if (len(css) not in (4, 5) or root.get("position") != "relative" or
                    root.pop("margin-bottom", "") != "10px" or
                    root.get("display") != ("grid-lanes" if lane else "grid") or
                    root.get("width") != "100px" or root.get("height" if lane else "grid-template-rows") != "20px"
                    or any(n["parent"] != start for n in nodes[start+1:stop]) or
                    any(item.get("position") != "absolute" or item.get("width") != "100%" for item in css[2:])):
                raise ValueError("unsupported maximums panel")
            tree = [dict(nodes[start], parent=-1)] + [dict(n, parent=0) for n in nodes[start+1:stop]]
            if not lane:
                yield diagram.request(tree, css, 0)
                continue
            row = _root(tree[0], root, True)
            for node, item in zip(tree[1:], css[1:], strict=True):
                box = boxes.dimensions(item)
                if text := node["text"].strip():
                    if item.get("height") != "20px" or item.get("position") == "absolute":
                        raise ValueError("unexpected maximums label")
                    box.update(boxes.text_run(text, item))
                diagram.decorate(node, item, box, False)
                row["children"].append(box)
            yield row


def _square(nodes, styles, ref, css, name):
    head, i = caption(nodes, styles)
    other, j = caption(ref, css)
    if head != other or any(n["tag"] != "div" or n["text"].strip() for n in nodes[i:]):
        raise ValueError("unexpected lane item caption or text")
    backdrop = []
    if styles[i].get("position") == "absolute":
        base = styles[i]
        if (nodes[i]["parent"] != -1 or base.keys() != BLOCK | {"position", "z-index", "background-color"}
                or base["z-index"] != "-1"):
            raise ValueError("unexpected external lane backdrop")
        backdrop = reference.frame(base, 0, 0, boxes.px(base["width"]), boxes.px(base["height"]), [0]*4)
        i += 1
    root = styles[i]
    if root.get("display") not in ("grid-lanes", "inline-grid-lanes") or nodes[i]["parent"] != -1:
        raise ValueError("missing item test grid")
    row = _root(nodes[i], root, True)
    k = i + 1
    while k < len(nodes):
        if nodes[k]["parent"] != i:
            raise ValueError("unexpected item nesting")
        s = styles[k]
        if k+1 < len(nodes) and nodes[k+1]["parent"] == k:
            block = styles[k+1]
            if (block.keys() - BLOCK - {"background-color", "display"} or not BLOCK <= block.keys()
                    or block.get("display", "block") not in ("block", "inline-block")):
                raise ValueError("unexpected item intrinsic block")
            child = _block(nodes[k], s, block)
            k += 1
        else:
            child = boxes.dimensions(s)
            diagram.decorate(nodes[k], s, child, False)
        row["children"].append(child)
        k += 1
    if not row["children"]:
        raise ValueError("empty lane item test")
    expected = reference.rectangles(ref[j:], css[j:])
    return row | dict(expected_rectangles=expected, reference=name, backdrop=backdrop)


def requests(nodes, styles, ref, css, name, path, flush):
    percentage = "item-percentage-sizes" in path
    if flush is not percentage:
        raise ValueError("unexpected lane item viewport")
    if "minmax-img" in path:
        from . import lanes_item_images
        return lanes_item_images.requests(nodes, styles, ref, css, name)
    if not percentage and "intrinsic-maximums" not in path:
        return [_square(nodes, styles, ref, css, name)]
    panels = _percentage if percentage else _maximums
    pairs = zip(panels(nodes, styles, True), panels(ref, css, False), strict=True)
    rows = []
    for a, b in pairs:
        if not percentage:
            # Track indicators may split a pixel exactly at its center.
            # Compare the original native commands and frame sizes.
            a["context"]["lane_position_frame"] = True
            for panel in (a, b):
                panel.update(property="lane-frame", intrinsic_gallery=True)
        rows.append(a | dict(reference_case=b, reference=name, panel_index=len(rows)))
    return rows
