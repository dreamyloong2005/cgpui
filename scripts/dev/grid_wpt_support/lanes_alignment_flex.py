"""Independent references made of nonshrinking flex rows or columns."""
from collections import defaultdict

from . import boxes, reference

_TEXT = reference.TEXT | {"border-" + side + "-color" for side in reference.SIDES}
_GAPS = {"column-gap", "row-gap"}
_ROOT = _TEXT | reference.BORDER | _GAPS | {"width", "height", "flex-direction", "justify-content"}
_ITEM = _TEXT | {"width", "height", "background-color", "align-self"}


def _place(value, reverse=False):
    if value in ("normal", "flex-start", "flex-end", "flow-start", "flow-end"):
        return "end" if value.endswith("end") != reverse else "start"
    if value not in ("start", "center", "end"):
        raise ValueError("unsupported flex strip alignment")
    return value


def _strip(nodes, clean, tree, i, rows, room):
    s, line = clean[i], tree[i]
    axis, main = ("column", "width") if rows else ("row", "height")
    other, cross = ("row", "height") if rows else ("column", "width")
    align, justify = ("align", "justify") if rows else ("justify", "align")
    direction = s.pop("flex-direction", "row")
    if (s.keys() - _TEXT - _GAPS - {cross, "align-items", "justify-content"} or
            direction not in (("row", "row-reverse") if rows else ("column", "column-reverse")) or
            not line or s.get("display") != "flex" or nodes[i]["text"].strip(reference.SPACE)):
        raise ValueError("expected a single unwrapped reference strip")
    reverse = direction.endswith("reverse")
    s[justify+"-content"] = _place(s.pop("justify-content", "normal"), reverse)
    cross_align = s.pop("align-items", "")
    if cross_align == "normal":
        raise ValueError("unsupported stretching cross alignment")
    orthogonal = not rows and all(clean[j].get("writing-mode") == "vertical-rl" and
                                  clean[j].get("height") == "min-content" for j in line)
    baseline = ("baseline", "last baseline")
    if (rows or orthogonal) and cross_align in baseline:
        s[align+"-items"] = cross_align
    elif not cross_align and orthogonal and all(clean[j].get("align-self") in baseline for j in line):
        pass  # All children override align-items.
    else:
        s[align+"-items"] = _place(cross_align)
    s["display"] = "grid"
    s["grid-template-"+other+"s"] = "minmax(0px, 1fr)"
    tracks = []
    total = boxes.px(s.get(axis+"-gap", "0px")) * (len(line)-1)
    for pos, j in enumerate(line, 1):
        item = clean[j]
        if (tree[j] or item.keys() - _ITEM - ({"writing-mode"} if orthogonal else set()) or
                not nodes[j]["text"].strip(reference.SPACE) or
                item.get("display", "block") != "block" or main not in item):
            raise ValueError("unsupported flex strip item")
        length = item[main]
        # min-content inline sizes already equal the automatic flex
        # minimum. A fixed main size needs proof of free space instead.
        if not ((rows or orthogonal) and length == "min-content"):
            value = boxes.px(length)
            if value <= 0:
                raise ValueError("expected positive strip item length")
            total += value
        if "align-self" in item:
            own = item.pop("align-self")
            item[align+"-self"] = own if orthogonal and own in baseline else _place(own)
        item["grid-"+axis+"-start"] = str(len(line)+1-pos if reverse else pos)
        item["grid-"+other+"-start"] = "1"
        tracks.append(length)
    if room and (total > boxes.px(room) or
                 "min-content" in tracks and len(set(tracks)) != 1):
        raise ValueError("possibly shrinking reference strip")
    s["grid-template-"+axis+"s"] = " ".join(reversed(tracks) if reverse else tracks)


def tracks(nodes, styles, flush):
    tree, clean = defaultdict(list), [dict(s) for s in styles]
    for i, n in enumerate(nodes):
        if "image" in n or not -1 <= n["parent"] < i:
            raise ValueError("unsupported flex alignment tree")
        tree[n["parent"]].append(i)
    for root in tree[-1]:
        outer = clean[root]
        grid = outer.get("display") == "grid"
        if (not tree[root] or nodes[root]["text"].strip(reference.SPACE) or
                grid and (outer.keys() - _ROOT - {"grid-template-rows", "align-content"} or
                          "grid-template-rows" not in outer) or
                not grid and (outer.get("display") != "flex" or outer.keys() - _ROOT or
                              outer.get("flex-direction", "row") not in ("row", "column"))):
            raise ValueError("unsupported alignment reference container")
        rows = "grid-template-rows" in outer if grid else outer.pop("flex-direction", "row") == "column"
        cross, main = ("height", "width") if rows else ("width", "height")
        room = outer.get(main)
        if rows and not room:
            room = str(boxes.root_box(outer, {"width": "800px" if flush else "784px"})["width"]) + "px"
        tracks = []
        for i in tree[root]:
            strip = clean[i]
            if (not grid and rows and strip.get("display") == "grid" and
                    strip.get("align-items") in ("baseline", "last baseline") and
                    strip.get("grid-auto-flow") == "column" and "flex-shrink" not in strip and
                    "flex-grow" not in strip and outer.get("height") == "min-content"):
                # An auto-height flex column has no negative free space.
                if boxes.px(strip.get(cross, "")) <= 0:
                    raise ValueError("expected a fixed-height baseline row")
                tracks.append(strip[cross])
                continue
            if not grid:
                if (strip.pop("flex-shrink", None) != "0" or boxes.px(strip.get(cross, "")) <= 0):
                    raise ValueError("expected fixed nonshrinking reference strips")
                tracks.append(strip[cross])
            _strip(nodes, clean, tree, i, rows, room)
        if not grid:
            outer["display"] = "grid"
            outer["grid-template-rows" if rows else "grid-template-columns"] = " ".join(tracks)
            outer["align-content" if rows else "justify-content"] = _place(outer.pop("justify-content", "normal"))
    return clean
