"""Grid-lanes static positions vs independently specified absolute and flex boxes."""
import re

from . import boxes, reference

FONT = {"font-family": "monospace", "line-height": "16px", "selected": True}
ALIGN = {"align-items": "center", "justify-content": "center", "display": "flex"}
OUTLINE = FONT | {"position": "relative", "outline-style": "solid"}
ROOT = OUTLINE.keys() | {"width", "height"}
FLEX = {"display", "column-gap", "row-gap", "flex-direction", "align-items"}
SIZE = {"width", "height"}
PAINT = FONT.keys() | ALIGN.keys() | {"background-color", "color"} | {f"border-{d}-color" for d in reference.SIDES}
POSITION = {"position", *reference.SIDES}
LEAF = PAINT | POSITION | SIZE
IN_GRID = {"direction", "grid-row-start", "grid-row-end", "grid-column-start", "grid-column-end"}
TRACKS = {"grid-template-rows", "grid-template-columns"}


def _groups(nodes, styles):
    starts = [i for i, n in enumerate(nodes) if n["parent"] == -1]
    if not starts or starts[0]:
        raise ValueError("missing top-level lane panels")
    for i, end in zip(starts, starts[1:]+[len(nodes)], strict=True):
        outer = {}
        if "position" not in styles[i]:
            outer = styles[i]
            if (outer.keys() != FONT.keys() | {"width"} or not FONT.items() <= outer.items()
                    or nodes[i]["tag"] != "div" or nodes[i]["text"].strip() or
                    i+1 == end or nodes[i+1]["parent"] != i):
                raise ValueError("unsupported lane panel wrapper")
            i += 1
        if (any(n["tag"] not in ("div", "item") for n in nodes[i:end]) or nodes[i]["tag"] != "div"
                or nodes[i]["text"].strip() or not OUTLINE.items() <= styles[i].items()):
            raise ValueError("invalid outlined lane panel")
        yield i, end, outer


def _xy(style, w, h, cw, ch):
    def offset(a, b, extent):
        if (a in style) == (b in style):
            raise ValueError("ambiguous absolute panel inset")
        return boxes.px(style[a]) if a in style else extent-boxes.px(style[b])
    return offset("left", "right", w-cw), offset("top", "bottom", h-ch)


def _record(node, style, rect):
    text = node["text"].strip(reference.SPACE)
    if (not FONT.items() <= style.items() or not reference.color(style.get("background-color", "transparent"))
            or not re.fullmatch(r"[1-9X]?", text) or not min(rect[2:]) > 0):
        raise ValueError("unverified label or empty positioned panel")
    if "display" in style and (not text.isdigit() or not ALIGN.items() <= style.items()):
        raise ValueError("expected a single centered digit")
    if text and (not style.get("display") and text != "X" or min(rect[2:]) < 16
                 or text == "X" and "direction" in style):
        raise ValueError("label may overflow its fixed panel")
    return (text, {k: v for k, v in style.items() if k in PAINT}), rect


def _reference(nodes, css, start, end, parent):
    root = css[start]
    if root.keys()-ROOT-FLEX or "height" not in root:
        raise ValueError("invalid absolute panel reference")
    w = boxes.px(root.get("width", parent.get("width", "784px")))
    h = boxes.px(root["height"])
    rects = [[0, 0, w, h]]
    labels, floats, flow = [], [], {}
    top = 0
    for i in range(start, end):
        s = css[i]
        if i == start or (s.get("flex-direction") == "row-reverse" and nodes[i]["parent"] == start):
            if not s.keys() & FLEX:
                continue
            if (s.get("display") != "flex" or s.get("flex-direction") != "row-reverse"
                    or s.get("align-items") not in ("flow-start", "flex-start", "stretch")
                    or "column-gap" not in s or "height" not in s or nodes[i]["text"].strip()
                    or i != start and s.keys()-FLEX-FONT.keys()-{"height", "margin-top"}):
                raise ValueError("unsupported reverse flex reference")
            margin = boxes.px(s.get("margin-top", "0px"))
            if margin < 0 or not FONT.items() <= s.items():
                raise ValueError("overlapping or restyled reverse flex reference")
            top += margin
            flow[i] = [w, top, boxes.px(s["height"]), boxes.px(s["column-gap"])]
            top += boxes.px(s["height"])
            continue
        parent_id = nodes[i]["parent"]
        if "width" not in s:
            raise ValueError("expected definite reference width")
        cw = boxes.px(s["width"])
        if s.get("position") == "absolute":
            if parent_id != start or s.keys()-LEAF:
                raise ValueError("unknown reference containing block")
            ch = boxes.px(s.get("height", "16px" if nodes[i]["text"] == "X" else ""))
            left, y = _xy(s, w, h, cw, ch)
            key, rect = _record(nodes[i], s, [left, y, cw, ch])
            labels.append(key)
            rects.append(rect)
        else:
            if (parent_id not in flow or s.keys()-PAINT-SIZE-{"flex-shrink"} or s.get("flex-shrink") != "0"
                    or not nodes[i]["text"].isdigit()):
                raise ValueError("expected inflexible labelled reference items")
            right, y, height, gap = flow[parent_id]
            ch = boxes.px(s.get("height", f"{height}px" if css[parent_id]["align-items"] == "stretch" else ""))
            if ch > height:
                raise ValueError("overflow in reverse flex reference")
            flow[parent_id][0] -= cw+gap
            floats.append(_record(nodes[i], s, [right-cw, y, cw, ch]))
    # The two independent flex rows have DOM order 1,3,2,4. Their
    # non-overlapping labels identify each fixed box unambiguously.
    if floats:
        floats.sort(key=lambda pair: pair[0][0])
        if ([key[0] for key, _ in floats] != [str(i+1) for i in range(len(floats))]
                or any(r[0] < 0 or r[1]+r[3] > h for _, r in floats)):
            raise ValueError("ambiguous reverse flex labels")
        labels = [key for key, _ in floats]+labels
        rects[1:1] = [r for _, r in floats]
    return rects, labels


def panels(nodes, styles, ref, css, name, root_case):
    rows = []
    for source, target in zip(_groups(nodes, styles), _groups(ref, css), strict=True):
        k, end, parent = source
        root = styles[k]
        if (parent != target[2] or root.get("display") != "grid-lanes"
                or root.keys()-ROOT-TRACKS-{"display", "align-content", "justify-content", "direction",
                                           "column-gap", "row-gap", "grid-lanes-direction"}
                or len(root.keys() & TRACKS) != 1):
            raise ValueError("unexpected lane placement declarations")
        reverse = "track-reverse" if "track-reverse" in name else "fill-reverse" if "fill-reverse" in name else None
        if reverse and root.get("grid-lanes-direction") != ("row " if "/row-" in name else "column ")+reverse:
            raise ValueError("missing native reversal")
        row = root_case(nodes[k], root, parent)
        rects, labels = _reference(ref, css, *target)
        if len(rects) != end-k:
            raise ValueError("incomplete positioned panel")
        seen_absolute = False
        for j, (key, rect) in enumerate(zip(labels, rects[1:], strict=True), k+1):
            s = styles[j]
            if (s.keys()-LEAF-IN_GRID or nodes[j]["parent"] != k or s.get("direction") != root.get("direction")
                    or s.get("position") not in (None, "absolute") or seen_absolute and not s.get("position")
                    or _record(nodes[j], s, rect)[0] != key):
                raise ValueError("unpaired positioned paint or label")
            seen_absolute |= s.get("position") == "absolute"
            child = boxes.dimensions(s)
            if not seen_absolute:
                if ("width" if row["context"]["lane_rows"] else "height") not in child:
                    raise ValueError("indefinite stacking extent")
            elif "height" not in child:
                if key[0] != "X" or "width" not in child or child["width"] < 16:
                    raise ValueError("unexpected automatic label height")
                child["height"] = boxes.px(s["line-height"])
            row["children"].append(child)
        if not seen_absolute:
            raise ValueError("missing out-of-flow item")
        rows.append(row | dict(expected_boxes=rects, matched_labels=[key[0] for key in labels]))
    return rows
