"""Resize one retained descendant after the author's offsetTop layout flush."""
import re

from . import boxes, reference
from .reftest_edges import Document
from .reftest_header import stylesheet

REPEAT = re.compile(r"grid-definition/grid-auto-repeat-dynamic-00[12]\.html|dynamic-grid-with-auto-fill\.html")
SUBGRID = re.compile(r"(?:grid-lanes/subgrid/grid-subgridded-to-grid-lanes/|subgrid/)"
                     r"dynamic-min-content-\d+\.html|subgrid/dynamic-subgridded-item-height\.html")
INNER = re.compile(r"\s*document\.body\.offsetHeight;\s*document\.getElementById\('inner'\)"
                   r"\.style\.(height)\s*=\s*'(\d+px)';\s*")
PROGRAM = re.compile(r"\s*document\.body\.offsetTop;\s*document\.getElementById\('target'\)"
                     r"\.style\.(width|height)\s*=\s*'(\d+px)';\s*")


class ResizeDocument(Document):
    def handle_starttag(self, tag, attrs):
        # The HTML parser implies a final closing div at EOF in some
        # diagrams. Only accept one outer div with no later element.
        if tag == "script" and len(self.stack) == 1 and self.nodes[self.stack[0]]["tag"] == "div":
            self.stack.pop()
        super().handle_starttag(tag, attrs)


def source(path, grid):
    fixture = ResizeDocument(path, grid)
    nodes = fixture.nodes
    block = path.name == "dynamic-subgridded-item-height.html"
    if (fixture.loose_text or fixture.stack or fixture.scripts_seen != 1 or len(fixture.scripts) != 1
            or any(fixture.document_attrs.values()) or any("image" in n for n in nodes)
            or not (match := (INNER if block else PROGRAM).fullmatch(fixture.scripts[0]))):
        raise ValueError("unsupported resize program")
    targets = [i for i, n in enumerate(nodes) if n["attrs"].get("id") == ("inner" if block else "target")]
    css = stylesheet(fixture.css)
    if (len(targets) != 1 or (not block and css.strip()) or "!" in css or "\\" in css
            or any("!" in n["attrs"].get("style", "") for n in nodes)):
        raise ValueError("ambiguous resize cascade")
    return dict(selector="*", nodes=nodes, css=css, images=[], check_wrapper=True,
                resize=(targets[0], *match.groups()))


def nested(nodes, styles, ref, ref_styles, name, resize, lanes, build, caption):
    _, i = caption(nodes, styles)
    target, axis, value = resize
    if axis == "height" and not lanes:
        return _block(nodes, styles, ref, ref_styles, name, target, i, value, build)
    if (target != len(nodes)-1 or target < i+2 or axis != "width"
            or not styles[target].get(axis, "").endswith("px")
            or styles[i].get("width") != "min-content"
            or any(n["tag"] != "div" or n["text"].strip() or n["parent"] != (j-1 if j > i else -1)
                   for j, n in enumerate(nodes[i:], i))
            or any(s.get("display") != "grid" or "subgrid" not in
                   (s.get("grid-template-rows"), s.get("grid-template-columns")) for s in styles[i+1:target])):
        raise ValueError("expected an unbranched subgrid resize")
    result = build(nodes, styles, ref, ref_styles, name, lanes=lanes)
    result.update(property="nested-item-size", to=axis+":"+value)
    return result


def _block(nodes, styles, ref, ref_styles, name, target, i, value, build):
    if (target != i+4 or len(nodes) != target+1 or nodes[target]["attrs"].get("id") != "inner"
            or any(n["tag"] != "div" or n["text"].strip() or n["parent"] != (j-1 if j > i else -1)
                   for j, n in enumerate(nodes[i:], i))):
        raise ValueError("expected a retained block inside one subgrid item")
    frame, grid, sub, item, inner = styles[i:]
    if (frame.keys() - {"width", "height", "background-color", "selected"} or
            grid.get("display") != "grid" or grid.keys() - {"grid-template-columns", "display", "selected"}
            or sub.get("display") != "grid" or sub.get("grid-template-columns") != "subgrid"
            or sub.get("overflow-x") != "clip" or sub.get("overflow-y") != "clip"
            or item.keys() - {"background-color", "selected"} or inner.keys() - {"selected"}):
        raise ValueError("unsupported subgrid block resize context")
    width, height = (boxes.px(frame.get(k, "")) for k in ("width", "height"))
    # The solid wrapper stays behind the native paint, and supplies its
    # width. Only the empty terminal block is created at mutation setup.
    subtree = [dict(n, parent=(-1 if j == i else j-1)) for j, n in enumerate(nodes[i+1:-1], i)]
    result = build(nodes[:i]+subtree, styles[:i]+styles[i+1:-1], ref, ref_styles, name)
    result["context"].update(width=width, change_index=0, change_descendant=True,
                             changed_child_height=boxes.px(value))
    result.update(property="position-update", backdrop=reference.frame(frame, 0, 0, width, height, [0]*4))
    return result


def repeat(nodes, styles, ref, ref_styles, name, resize, lanes, build, caption):
    _, i = caption(nodes, styles)
    target, axis, value = resize
    host, child = styles[i], styles[-1]
    minimum = "min-" + axis
    cross = "height" if axis == "width" else "width"
    tracks = "grid-template-" + ("columns" if axis == "width" else "rows")
    if (lanes or target != i or i+2 != len(nodes) or nodes[-1]["parent"] != i
            or any(n["tag"] != "div" or n["text"].strip() for n in nodes[i:])
            or host.keys() - {"width", "height", "selected"} or not host.get(axis, "").endswith("px")
            or child.get("display") not in ("grid", "inline-grid")
            or child.keys() - {cross, minimum, tracks, "display", "background-color", "selected"}
            or not child.get(cross, "").endswith("px") or not child.get(minimum, "").endswith("%")
            or not child.get(tracks, "").startswith("repeat(auto-fill,")):
        raise ValueError("unsupported repeat minimum resize")
    before, after = (boxes.root_box(child, parent)["min_"+axis]
                     for parent in (host, host | {axis: value}))
    tree = nodes[:i]+[dict(nodes[-1], parent=-1)]
    simple = {k: v for k, v in child.items() if k != minimum}
    result = build(tree, styles[:i]+[simple], ref, ref_styles, name)
    if axis == "width":
        result["context"]["initial_width"] = boxes.px(host[axis])
        result["context"]["available_width"] = boxes.px(value)
    result["context"].update(initial_minimum=before, final_minimum=after)
    result.update(property="repeat-minimum", to=axis)
    return result
