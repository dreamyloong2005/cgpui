"""Adjacent Grid boxes above an opaque negative-stack-level underlay."""
import re

from . import ahem_reference, backdrop, boxes, diagram, reference
from .parsing_cases import case

METRICS = ahem_reference.METRICS
FRAME = METRICS | {"background-color", "width", "height", "grid-template-columns",
                   "grid-template-rows", "justify-content", "align-content"}


def matches(nodes, styles, first):
    return (styles[first].get("z-index") == "-1" and first+1 < len(nodes)
            and styles[first+1].get("display") in ("grid", "inline-grid")
            and any(n["parent"] == -1 for n in nodes[first+2:]))


def _text(node, children):
    bounds = [0, *node.get("offsets", []), len(node["text"])]
    if len(bounds) != len(children)+2 or bounds != sorted(bounds) or node.get("has_comment"):
        raise ValueError("unknown text sequence boundaries")
    return [node["text"][a:b] for a, b in zip(bounds, bounds[1:])]


def _word(text, optional=False):
    # U+0070 and U+00C9 are not full-em squares in Ahem.
    text = text.strip(reference.SPACE)
    if not (optional and not text) and not re.fullmatch("[A-Za-oq-z0-9]+", text):
        raise ValueError("expected one square-glyph word")
    return text


def _item(nodes, styles, tree, i):
    n, s = nodes[i], styles[i]
    if n["tag"] not in ("span", "div") or s.keys() - METRICS or s.get("display", "block") != "block":
        raise ValueError("unsupported blockified Grid item")
    children = tree[i]
    parts = _text(n, children)
    if not children:
        word = _word(parts[0])
    elif len(children) == 1:
        j, = children
        nested = styles[j]
        font = {k: v for k, v in nested.items() if k != "display"}
        if (nodes[j]["tag"] not in ("div", "span") or tree[j] or nodes[j].get("has_comment")
                or font != {k: v for k, v in s.items() if k != "display"}):
            raise ValueError("unsupported child of a text item")
        middle = nodes[j]["text"]
        if nested.get("display") == "inline":
            word = _word(parts[0]+middle+parts[1])
        elif nested.get("display", "block") == "block":
            # Separate anonymous block before/after the nested block, not
            # additional Grid items. Preserve forced breaks in the Ahem run.
            words = [_word(part, True) for part in [parts[0], middle, parts[1]]]
            word = "\0".join(filter(None, words))
            if not word:
                raise ValueError("empty mixed block item")
        else:
            raise ValueError("unexpected text item display")
    else:
        raise ValueError("unknown mixed item formatting")
    run = boxes.text_run(word, s)
    if run["space_width"] != run["line_height"] or run["space_width"] <= 0:
        raise ValueError("unknown Ahem line height")
    diagram.put_color(run, "glyph", reference.color(s.get("color", "rgb(0, 0, 0)")))
    if "glyph_r" not in run:
        raise ValueError("transparent Ahem item")
    return run


def request(nodes, styles, start, flush):
    back = styles[start]
    if back.get("z-index") != "-1":
        raise ValueError("expected underlay below content")
    backdrop.check_block(nodes[start], back, -1, {"z-index"})
    layers = reference.frame(back, 0, 0, reference.length(back["width"]),
                             reference.length(back["height"]), [0]*4)
    tree = {i: [] for i in range(start + 1, len(nodes))}
    roots = []
    for i in tree:
        parent = nodes[i]["parent"]
        if parent == -1:
            roots.append(i)
        elif start < parent < i:
            tree[parent].append(i)
        else:
            raise ValueError("invalid sibling subtree")
    if not 2 <= len(roots) <= 16:
        raise ValueError("expected adjacent grids")
    display = styles[roots[0]]["display"]
    inline = display == "inline-grid"
    width = 800 if flush else 784
    groups = []
    for i in roots:
        n, s = nodes[i], styles[i]
        if (n["tag"] != "div" or s.keys() - FRAME or s.get("display") != display
                or (inline and groups and n.get("space_before", True))):
            raise ValueError("unsupported intervening inline space or mixed grid flow")
        frame = boxes.root_box(s, {"width": f"{width}px"})
        if any(k in s and not s[k].endswith("px") for k in ("width", "height")):
            raise ValueError("indefinite content frame size")
        frame.pop("available_width", None)
        frame["template"] = boxes.template(s)
        diagram.put_color(frame, "fill", reference.color(s.get("background-color", "transparent")))
        content = frame["children"] = []
        for j, part in enumerate(_text(n, tree[i])):
            if part:
                if _word(part, True):
                    metrics = boxes.text_run(part, s)
                    if metrics["space_width"] != metrics["line_height"]:
                        raise ValueError("unknown anonymous line height")
                    frame["space_width"] = metrics["space_width"]
                    diagram.put_color(frame, "glyph", reference.color(s.get("color", "rgb(0, 0, 0)")))
                    if "glyph_r" not in frame:
                        raise ValueError("transparent anonymous Ahem item")
                content.append(dict(declarations=part, direct_text=True))
            if j < len(tree[i]):
                content.append(_item(nodes, styles, tree, tree[i][j]))
        groups.append(frame)
    result = case(nodes[start+1]["line"], "reftest", property="content-flow",
                  context=dict(width=width, inline_line=inline), children=groups)
    return result, layers
