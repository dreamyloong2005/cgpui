"""Independent inline-block and unwrapped flex references for shared axes."""
from collections import defaultdict

from . import backdrop, boxes, reference

TEXT = {"font-size", "line-height", "selected"}
FILL = TEXT | {"background-color"}


def strips(nodes, styles):
    # The reference explicitly groups each strip. Preserve those groups,
    # even when adjacent lanes have different numbers of children. The
    # strips never use the test's auto-placement or fitted tolerance.
    tree = defaultdict(list)
    clean = [s.copy() for s in styles]
    if len(nodes) != len(styles):
        raise ValueError("missing strip styles")
    for i, n in enumerate(nodes):
        if n["text"].strip() or "image" in n or n["tag"] != "div" or n["parent"] >= i:
            raise ValueError("expected plain shared lane strips")
        tree[n["parent"]].append(i)
    converted = set()
    for i, s in enumerate(styles):
        if s.get("display") != "flex" or i in converted:
            continue
        parent = nodes[i]["parent"]
        if parent < 0 or styles[parent].get("display") != "grid" or not tree[i]:
            raise ValueError("missing ordinary reference subgrid")
        cols = styles[parent].get("grid-template-columns") == "subgrid"
        direction = "column" if cols else "row"
        main = "height" if cols else "width"
        axis = "row" if cols else "column"
        margin = "margin-top" if cols else "margin-left"
        outer = nodes[parent]["parent"]
        subaxis = "column" if cols else "row"
        allowed = FILL | {"display", "grid-template-"+subaxis+"s", "grid-"+subaxis+"-start",
                          "align-self", "justify-self", "align-content", "justify-content"}
        if (outer < 0 or styles[outer].get("display") != "inline-grid" or
                styles[parent].get("grid-template-"+subaxis+"s") != "subgrid" or
                styles[parent].keys() - allowed or tree[outer][0] != parent):
            raise ValueError("expected an auto-sized strip on one shared axis")
        sizes = styles[outer].get("grid-template-"+axis+"s", "").split()
        if not sizes:
            raise ValueError("indefinite strip context")
        # Only translate a single unwrapped line that cannot shrink.
        # With auto, the first track's intrinsic minimum fits the line;
        # a fixed track with a flexible slot must fit its entire basis.
        room = None if sizes[0] == "auto" else boxes.px(sizes[0])
        basis = boxes.px(s.get(axis+"-gap", "0px")) * (len(tree[i])-1)
        if (s.get("flex-direction", "row") != direction or
                s.keys() - TEXT - {"display", "flex-direction", "column-gap", "row-gap"}):
            raise ValueError("unexpected flex reference direction or style")
        tracks = []
        for j in tree[i]:
            item = clean[j]
            if item.get("flex-grow") == "1":
                if item.keys() - FILL - {"display", "flex-grow", "justify-content", "flex-direction"}:
                    raise ValueError("unexpected flexing slot")
                del item["flex-grow"]
                if tree[j]:
                    if (len(tree[j]) != 1 or item.get("display") != "flex" or
                            item.get("flex-direction", "row") != direction or item.get("justify-content") != "center"):
                        raise ValueError("unsupported centered slot")
                    leaf = clean[tree[j][0]]
                    if leaf.keys() - FILL - {main} or boxes.px(leaf.get(main, "0px")) <= 0:
                        raise ValueError("expected a sized flex leaf")
                    item.pop("flex-direction", None)
                    item["display"] = "grid"
                    item["grid-template-"+axis+"s"] = leaf[main]
                    basis += boxes.px(leaf[main])
                    item["align-content" if cols else "justify-content"] = item.pop("justify-content")
                    converted.add(j)
                elif item.keys() - FILL:
                    raise ValueError("expected empty growing leaf")
                tracks.append("1fr")
            else:
                if (tree[j] or item.keys() - FILL - {main, margin} or
                        boxes.px(item.get(main, "0px")) <= 0 or item.get(margin, "auto") != "auto"):
                    raise ValueError("unexpected flex item size")
                tracks.append("minmax("+item[main]+",1fr)" if margin in item else item[main])
                basis += boxes.px(item[main])
        slots = sum("1fr" in v for v in tracks)
        if slots and (slots > 1 or room is None or basis > room):
            raise ValueError("ambiguous or shrinking flexible slots")
        clean[i].pop("flex-direction", None)
        clean[i]["display"] = "grid"
        clean[i]["grid-template-"+axis+"s"] = " ".join(tracks)
        converted.add(i)
    if not converted:
        raise ValueError("missing grouped flex reference")
    return clean


def _ink(tree, styles):
    x = y = 0
    paint = []
    for i, (node, style) in enumerate(zip(tree, styles, strict=True)):
        allowed = FILL | {"width", "height"}
        border = [0]*4
        if not i:
            allowed |= {"display", "vertical-align"}
        if i == 1:
            allowed |= {"box-sizing"} | reference.BORDER
            allowed |= {k+"-"+s for k in ("margin", "padding") for s in reference.SIDES}
            if style.get("box-sizing") != "border-box":
                raise ValueError("reference decoration needs border-box")
            border = [boxes.px(style.get("border-"+s+"-width", "0px")) for s in reference.SIDES]
            if any(boxes.px(style.get("margin-"+s, "0px")) < 0 for s in reference.SIDES):
                raise ValueError("overlapping inline-block reference")
            x += boxes.px(style.get("margin-left", "0px"))
            y += boxes.px(style.get("margin-top", "0px"))
        if (node["tag"] != "div" or node["text"].strip() or node["parent"] != i-1 or
                style.keys() - allowed or "image" in node):
            raise ValueError("unsupported inline-block reference")
        w, h = [boxes.px(style.get(k, "0px")) for k in ("width", "height")]
        if min(w, h) <= 0:
            raise ValueError("missing independent block dimensions")
        if not i:
            size = [w, h]
        paint.extend(reference.frame(style, x, y, w, h, border))
        x += border[3] + boxes.px(style.get("padding-left", "0px"))
        y += border[0] + boxes.px(style.get("padding-top", "0px"))
    if not paint:
        raise ValueError("empty block reference")
    return size, paint


def _frames(nodes, styles):
    roots = [i for i, n in enumerate(nodes) if n["parent"] == -1]
    if not roots or roots[0] or len(nodes) != len(styles):
        raise ValueError("missing alignment frames")
    for i, stop in zip(roots, [*roots[1:], len(nodes)], strict=True):
        yield backdrop._slice(nodes, i, stop, 0), styles[i:stop]


def fixed(test, styles, ref, css, name, flush, parts):
    out = []
    for (a, sa), (b, sb) in zip(_frames(test, styles), _frames(ref, css), strict=True):
        if a[0]["tag"] in ("br", "p"):
            if (len(a) != 1 or len(b) != 1 or a[0]["tag"] != b[0]["tag"] or a[0]["text"] != b[0]["text"]
                    or sa != sb or sa[0].keys() - TEXT - {"display"}):
                raise ValueError("different captions or breaks")
            continue
        if (not flush or sa[0].get("display") != "inline-grid" or sb[0].get("display") != "inline-block" or
                a[0].get("space_before") != b[0].get("space_before") or
                any(sa[0].get(k) != sb[0].get(k) for k in TEXT | {"vertical-align"})):
            raise ValueError("different inline-block contexts")
        (row, flow), = parts(a, sa, flush, True)
        if any(flow[0]):
            raise ValueError("unmatched inline-block margins")
        size, paint = _ink(b, sb)
        if "vertical-align" not in sb[0]:
            size.append(size[1])  # Empty inline-block baseline is its bottom margin edge.
        row.update(panel_index=len(out), expected_frame=size, expected_rectangles=paint, reference=name)
        out.append(row)
    if not out:
        raise ValueError("empty alignment comparison")
    return out
