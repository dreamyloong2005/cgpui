"""Paired block alignment samples separated by normal-flow headings."""
import re

from . import boxes, lanes_alignment_axes, lanes_alignment_flex, lanes_series


def _roots(nodes):
    return [i for i, n in enumerate(nodes) if n["parent"] == -1]


def _labelled(nodes, styles):
    roots = _roots(nodes)
    return ((len(roots) >= 4 or len(roots) == 2 and "baseline" in styles[roots[-1]].get("align-items", ""))
            and not len(roots) % 2 and
            all(styles[i].get("display", "block") == "block" and nodes[i]["tag"] in ("div", "p")
                and nodes[i]["text"].strip() for i in roots[::2]) and
            all(styles[i].get("display") == "grid-lanes" for i in roots[1::2]))


def matches(nodes, styles):
    roots = _roots(nodes)
    if lanes_alignment_axes.matches(nodes, styles, roots):
        return True
    return _labelled(nodes, styles) or (len(roots) >= 2 and all(
        styles[i].get("display") == "grid-lanes" for i in roots) and (
        all(styles[i].get("vertical-align") == "top" for i in roots) or
        all("fill-reverse" in styles[i].get("grid-lanes-direction", "") and
            ("justify-content" in styles[i] or styles[i].get("grid-lanes-pack") == "dense") for i in roots) or
        all("margin-bottom" in styles[i] and "width" in styles[i] for i in roots) and
        any(n["parent"] != -1 and any(s.get(k, "").startswith("-") for k in ("margin-left", "margin-top"))
            for n, s in zip(nodes, styles, strict=True))))


def _strip_labels(nodes, styles):
    roots = _roots(nodes)
    labels = []
    if len(roots) % 2 or not 2 <= len(roots) <= 128:
        raise ValueError("expected alternating captions and lane samples")
    # A static block caption produces the same displacement on each side.
    # Integer line heights and nonnegative margins preserve the sampling
    # phase. No child, pseudo-element or additional paint can be skipped.
    fields = {"font-family", "font-size", "line-height", "selected", "margin-top", "margin-bottom"}
    for i, sample in zip(roots[::2], roots[1::2], strict=True):
        n, s = nodes[i], styles[i]
        if (sample != i+1 or n["tag"] not in ("div", "p") or n.get("offsets") or "image" in n or
                not re.fullmatch(r"[a-zA-Z0-9 :;()/-]{1,70}", n["text"]) or s.keys() - fields or
                s.get("font-family") != "monospace" or s.get("font-size", "16px") != s.get("line-height") or
                any(not re.fullmatch(r"\d+px", s.get(k, "0px")) for k in ("line-height", "margin-top", "margin-bottom"))
                or boxes.px(s["line-height"]) <= 0):
            raise ValueError("unsupported alignment caption")
        labels.append((n["tag"], n["text"], s))
    headings = set(roots[::2])
    tree, css, remap = [], [], {-1: -1}
    for i, (n, s) in enumerate(zip(nodes, styles, strict=True)):
        if i in headings:
            continue
        if n["parent"] not in remap:
            raise ValueError("dangling alignment frame child")
        remap[i] = len(tree)
        tree.append(dict(n, parent=remap[n["parent"]]))
        css.append(s)
    return labels, tree, css


def _baseline(nodes, styles):
    # The native label host measures baselines per item. Resolve only
    # auto align-self against its actual row container. All other values
    # must survive the regular baseline label validator unchanged.
    clean = [dict(s) for s in styles]
    for n, s in zip(nodes, clean, strict=True):
        parent = n["parent"]
        if parent == -1 or "baseline" not in styles[parent].get("align-items", ""):
            continue
        root = clean[parent]
        if (nodes[parent]["parent"] != -1 or root.get("grid-lanes-direction") != "row fill-reverse" or
                "grid-template-rows" not in root or "align-self" in s):
            raise ValueError("unsupported lane baseline context")
        s["align-self"] = styles[parent]["align-items"]
        root.pop("align-items", None)
    return clean


def requests(test, styles, ref, ref_styles, name, flush, build, caption):
    if lanes_alignment_axes.matches(test, styles, _roots(test)):
        return lanes_alignment_axes.requests(test, styles, ref, ref_styles, name, flush)
    labelled = _labelled(test, styles)
    top = all(styles[i].get("vertical-align") == "top" for i in _roots(test))
    if labelled:
        headings, test, styles = _strip_labels(test, styles)
        other, ref, ref_styles = _strip_labels(ref, ref_styles)
        if headings != other:
            raise ValueError("different alignment headings")
        styles = _baseline(test, styles)
    # vertical-align has no effect on a block-level grid-lanes box.
    styles = [({k: v for k, v in s.items() if k != "vertical-align"}
               if n["parent"] == -1 and s.get("display") == "grid-lanes" else s)
              for n, s in zip(test, styles, strict=True)]
    if all(ref_styles[i].get("position") == "relative" and "display" not in ref_styles[i]
           for i in _roots(ref)):
        ref_styles = _absolute(ref, ref_styles)
    elif all(ref_styles[i].get("display") == "flex" for i in _roots(ref)) or (
            labelled and any(s.get("display") == "flex" for s in ref_styles)):
        ref_styles = lanes_alignment_flex.tracks(ref, ref_styles, flush)
    results = lanes_series.requests(test, styles, ref, ref_styles, name, flush, build, caption)
    dense = all(styles[i].get("grid-lanes-pack") == "dense" and
                "fill-reverse" in styles[i].get("grid-lanes-direction", "") for i in _roots(test))
    for case in results:
        if case.get("property") == "lane-frame" and (labelled or top or dense):
            case["alignment_frame"] = True
    return results


def _absolute(nodes, styles):
    clean = [dict(s) for s in styles]
    for n, s in zip(nodes, clean, strict=True):
        if n["tag"] != "div" or "image" in n:
            raise ValueError("unsupported alignment reference")
        if n["parent"] == -1:
            # Independent positioned children, no static positions or
            # in-flow content: a fixed-size reference needs no tracks.
            if (n["text"].strip() or s.keys() - {"selected", "width", "height", "margin-bottom", "position"}
                    or any(boxes.px(s.get(axis, "")) <= 0 for axis in boxes.SIDES)):
                raise ValueError("expected a fixed reference frame")
            s["display"] = "grid"
        elif (nodes[n["parent"]]["parent"] != -1 or s.get("position") != "absolute" or
              s.keys() - {"selected", "background-color", "width", "height", "position", "left", "top"}
              or any(not s.get(k, "").endswith("px") for k in ("left", "top", "width", "height"))):
            raise ValueError("ambiguous reference offsets")
    return clean
