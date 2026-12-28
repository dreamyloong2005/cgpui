"""Independent ordinary Grid sizing diagrams with flat opaque references."""
import re

from . import boxes, diagram, reference
from .parsing_cases import case

TILE = re.compile(r'\.([-\w]+)\s*\{\s*width\s*:\s*\d+px;\s*height\s*:\s*\d+px;\s*'
                  r'background\s*:\s*linear-gradient\([^(){}]+\)\s*no-repeat\s*;\s*'
                  r'background-size\s*:\s*(\d+px)\s+(\d+px)\s*;?\s*\}')
GRADIENT = re.compile(r'linear-gradient\((rgb\([\d, ]+\)),\s*\1\)')


def _tile(doc, styles, start):
    nodes = doc["nodes"]
    root, tile, back = styles[start:]
    rule = TILE.search(doc["css"])
    color = GRADIENT.fullmatch(tile.get("background-image", ""))
    if (not rule or not color or len(re.findall(r'\bbackground-[\w-]+\s*:', doc["css"], re.I)) != 1
            or len(re.findall(r'linear-gradient\(', doc["css"], re.I)) != 1
            or rule[1] not in nodes[start+1]["attrs"].get("class", "").split()
            or any("style" in n["attrs"] or n["text"].strip() for n in nodes[start:])
            or [n["parent"] for n in nodes[start:]] != [-1, start, start]
            or tile.keys() != {"width", "height", "background-image", "selected"}
            or root.get("position") != "relative" or back.get("position") != "absolute"
            or int(back.get("z-index", "0")) >= 0):
        raise ValueError("unexpected gradient layer or position")
    flat = {k: v for k, v in tile.items() if k != "background-image"}
    row = diagram.request(nodes, [*styles[:start], root, flat, back], start)
    image = row["children"][0]
    image.update(tile_width=boxes.px(rule[2]), tile_height=boxes.px(rule[3]))
    diagram.put_color(image, "tile", reference.color(color[1]))
    return row | dict(property="algorithm-tile")


def _atom(nodes, styles, start):
    root, item, atom = styles[start:]
    if ([n["parent"] for n in nodes[start:]] != [-1, start, start+1]
            or any(n["tag"] != "div" or n["text"].strip() for n in nodes[start:])
            or root.get("display") != "inline-grid"
            or item.keys() - reference.BORDER - {"min-width", "grid-column-start", "grid-column-end", "selected"}
            or atom.keys() != {"display", "width", "height", "selected"} or atom["display"] != "inline-block"):
        raise ValueError("expected an empty unpainted inline-block")
    row = diagram.request(nodes[:-1], styles[:-1], start)
    row["children"][0].update(inline_width=boxes.px(atom["width"]), inline_height=boxes.px(atom["height"]),
                              text_em=boxes.px(item.get("font-size", "16px")))
    return row | dict(property="algorithm-atom")


def _canvas(nodes, styles, start, after):
    frame, grid, canvas = styles[start:]
    image = nodes[-1].get("image", {})
    if (frame.keys() != {"selected"} or [n["parent"] for n in nodes[start:]] != [-1, start, start+1]
            or [n["tag"] for n in nodes[start:]] != ["div", "div", "canvas"]
            or any(n["text"].strip() for n in nodes[start:]) or not image.get("image_canvas")
            or grid.keys() != {"display", "height", "background-color", "selected"}
            or grid["display"] != "inline-grid" or grid["height"] != "100%" or not 0 < after <= 584
            or canvas.keys() != {"min-width", "overflow-x", "overflow-y", "aspect-ratio", "height", "selected"}
            or any(canvas["overflow-"+d] != "clip" for d in "xy") or canvas["height"] != "100%"
            or canvas["aspect-ratio"] != f'auto {image["image_width"]} / {image["image_height"]}'):
        raise ValueError("unexpected retained canvas layout")
    row = diagram.request(nodes, styles, start+1)
    row["context"].update(final_height=after)
    return row | dict(property="algorithm-canvas")


def _append(nodes, styles, start, count):
    roots = [i for i in range(start, len(nodes)) if nodes[i]["parent"] == -1]
    if roots != [start, start+count+2] or len(nodes) != start + 2*(count+2):
        raise ValueError("unexpected append targets")
    children = []
    for j in roots:
        end, s = j+count+2, styles[j]
        if (s.get("display") != "grid" or s.keys() - boxes.GRID - {"width", "height", "background-color", "selected"}
                or not {"width", "height"} <= s.keys()
                or any(n["parent"] != j for n in nodes[j+1:end])):
            raise ValueError("expected definite sibling Grids")
        tree = diagram.request(nodes[:end], styles[:end], j)
        children.append(dict(tree["context"], template=tree["declarations"], children=tree["children"]))
    return case(nodes[start]["line"], "reftest", property="algorithm-append", context={}, children=children)


def single(doc, styles, start):
    nodes = doc["nodes"]
    remaining = len(nodes)-start
    if "appended" in doc:
        return _append(nodes, styles, start, doc["appended"])
    if "height" in doc and remaining == 3:
        return _canvas(nodes, styles, start, doc["height"])
    if remaining == 3 and "background-image" in styles[start+1]:
        return _tile(doc, styles, start)
    if remaining == 3 and styles[-1].get("display") == "inline-block":
        return _atom(nodes, styles, start)
    # Keep Ahem measurement and item fills. Only the color of a text
    # run with precisely zero alpha can be normalized to transparent.
    if remaining == 2 and re.fullmatch(r"rgba\(\d+, \d+, \d+, 0\)", styles[-1].get("color", "")):
        if any(k.endswith("-width") and k.startswith("border-") for k in styles[-1]):
            raise ValueError("nonempty transparent border")
        normalized = styles[-1] | {"color": "transparent"}
        return diagram.request(nodes, [*styles[:-1], normalized], start)
    raise ValueError("unsupported sizing diagram")


def margins(nodes, styles, ref, css, name):
    if (not nodes[0]["text"].strip() or nodes[0]["text"] != ref[0]["text"] or len(nodes) != len(ref)
            or styles[0] != css[0] or styles[0].keys() != {"selected"}):
        raise ValueError("different margin gallery annotations")
    roots = [i for i, n in enumerate(nodes) if n["parent"] == -1]
    if roots != [i for i, n in enumerate(ref) if n["parent"] == -1] or len(roots) < 2 or roots[:2] != [0, 1]:
        raise ValueError("different gallery roots")
    rows = []
    for i, end in zip(roots[1:], [*roots[2:], len(nodes)], strict=True):
        pattern = [-1, i] + [i+1]*(end-i-2)
        if (styles[i] != css[i] or styles[i].keys() != {"position", "margin-bottom", "selected"}
                or styles[i]["position"] != "relative" or boxes.px(styles[i]["margin-bottom"]) < 0
                or any([n["parent"] for n in tree[i:end]] != pattern or
                       any(n["tag"] != "div" or n["text"].strip() for n in tree[i:end]) for tree in (nodes, ref))
                or not {"width", "height", "background-color"} <= css[i+1].keys()
                or css[i+1].keys() - {"width", "height", "background-color", "selected"}
                or "background-color" not in styles[i+1] or any(
                    t.get("direction") != styles[i+1].get("direction") or
                    t.get("writing-mode") != styles[i+1].get("writing-mode") for t in styles[i+2:end])):
            raise ValueError("unexpected vertical margin gallery frame")
        row = diagram.request(nodes[:end], styles[:end], i+1)
        # The reference grid is a plain, unpositioned block. Its
        # absolute descendants use the outer relative wrapper as CB.
        group = [dict(ref[i+1], parent=-1), *(dict(n, parent=0) for n in ref[i+2:end])]
        # With no in-flow children, padding or borders the static
        # horizontal position of an auto-inset block is the left edge.
        if any(t.get("position") != "absolute" or not {"width", "height", "top"} <= t.keys() or
               t.keys() - {"position", "left", "top", "width", "height", "background-color", "selected"}
               for t in css[i+2:end]):
            raise ValueError("unexpected margin gallery match")
        layers = [{"left": "0px"} | t for t in css[i+2:end]]
        expected = reference.rectangles(group, [css[i+1] | {"position": "relative"}, *layers])
        rows.append(row | dict(reference=name, expected_rectangles=expected, panel_index=len(rows)))
    return rows
