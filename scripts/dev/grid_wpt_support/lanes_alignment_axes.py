"""Independent physical frames for empty directional and alignment-alias samples."""
import re

from . import boxes, diagram, lanes_diagram, protocol, reference
from .parsing_cases import case


def matches(nodes, styles, roots):
    if len(roots) < 2 or any(n["text"].strip(reference.SPACE) for n in nodes):
        return False
    return (all(styles[i].get("font-size") == "0px" and "display" not in styles[i] for i in roots)
            and any(s.get("display") == "inline-grid-lanes" for s in styles) or
            all(styles[i].get("display") == "grid-lanes" and
                styles[i].keys() & {"writing-mode", "direction"} and "margin-bottom" in styles[i]
                for i in roots))


def _alias(n, style):
    # The cascade canonicalizes flex-start to flow-start. Forward the
    # authored spelling to each native parser only when it is the sole
    # inline property and the computed result confirms the same value.
    raw = n.get("attrs", {}).get("style", "").strip()
    if not raw:
        return style
    prop = re.fullmatch(r"((?:justify|align)-(?:content|items|self)):\s*((?:flex|flow)-(start|end));?", raw)
    if not prop or style.get(prop[1]) not in (prop[2], "flow-"+prop[3]):
        raise ValueError("ambiguous alignment alias")
    return style | {prop[1]: prop[2]}


def _inline(nodes, styles, roots, flush):
    for row, stop in zip(roots, [*roots[1:], len(nodes)], strict=True):
        s = styles[row]
        if (nodes[row]["tag"] != "div" or s.keys() - {"selected", "font-family", "line-height", "font-size"}
                or s.get("font-size") != "0px" or s.get("line-height") != "0px" or
                (stop-row-1) % 2 or stop <= row+1):
            raise ValueError("expected zero-strut inline alignment row")
        # Zero-size inline whitespace contributes no advance. Each frame
        # is top-aligned; no wrapping or baseline interaction is admitted.
        cursor = 0
        for i in range(row+1, stop, 2):
            n, leaf = nodes[i:i+2]
            root, item = _alias(n, dict(styles[i])), _alias(leaf, styles[i+1])
            if (n["parent"] != row or leaf["parent"] != i or n["tag"] != "div" or leaf["tag"] != "item" or
                    root.get("display") != "inline-grid-lanes" or root.pop("vertical-align", None) != "top" or
                    root.get("font-size") != "0px" or not {"width", "height"} <= root.keys() or
                    root.keys() & {"position", "direction", "writing-mode"} or
                    item.keys() - reference.TEXT - {"width", "height", "align-self", "justify-self", "background-color"}):
                raise ValueError("unsupported inline alignment sample")
            margins = tuple(boxes.px(root.pop("margin-"+k, "0px")) for k in reference.SIDES)
            if any(m < 0 or not m.is_integer() for m in margins):
                raise ValueError("overlapping inline alignment samples")
            tree = [dict(n, parent=-1), dict(leaf, parent=0)]
            result = lanes_diagram.request(tree, [root, item], 0, flush)
            context = result["context"]
            w, h = (context.get(axis, 0)+sum(context.get(k+"_"+side, 0)
                                              for k in ("border", "padding") for side in sides)
                    for axis, sides in boxes.SIDES.items())
            origin = row, cursor + margins[3], margins[0], w, h
            cursor += w+margins[1]+margins[3]
            if (min(w, h) <= 0 or not float(w).is_integer() or not float(h).is_integer() or
                    cursor > (800 if flush else 784)):
                raise ValueError("wrapping or indefinite inline samples")
            yield result, (origin, margins)


def _directional(nodes, styles, roots, flush):
    for i, stop in zip(roots, [*roots[1:], len(nodes)], strict=True):
        tree = [nodes[i]]
        s = dict(styles[i])
        gap = boxes.px(s.pop("margin-bottom", "0px"))
        if not gap.is_integer() or gap < 0 or nodes[i]["tag"] != "div" or i+1 >= stop:
            raise ValueError("expected simple alignment sample")
        for n in nodes[i+1:stop]:
            if n["parent"] != i or n["tag"] not in ("item", "div"):
                raise ValueError("unexpected directional descendant")
            tree.append(dict(n, parent=0))
        leaves = styles[i+1:stop]
        css = [s, *leaves]
        if s.get("position") == "relative" and "display" not in s:
            if (s.keys() - {"width", "height", "position", "selected"} or
                    any(a.get("position") != "absolute" or not {"left", "top", "width", "height"} <= a.keys()
                        or a.keys() - {"selected", "position", "width", "height", "top", "left", "background-color"}
                        for a in leaves)):
                raise ValueError("expected fixed absolute alignment reference")
            s["display"] = "grid"
            yield diagram.request(tree, css, 0, flush=flush), gap
        elif s.get("display") == "grid-lanes" and s.get("writing-mode") == "vertical-rl":
            if (s.keys() - {"display", "width", "height", "grid-template-columns", "writing-mode",
                            "selected", "column-gap", "row-gap"} or "grid-template-columns" not in s or
                    any(boxes.px(s.get(k, "")) <= 0 for k in boxes.SIDES) or
                    any(a.keys() - {"selected", "width", "background-color", "writing-mode", "align-self"}
                        or a.get("writing-mode") != "vertical-rl" or boxes.px(a.get("width", "")) <= 0
                        for a in leaves)):
                raise ValueError("unsupported orthogonal lane item")
            # Keep the writing mode: native lane geometry establishes
            # both physical axes and the stacking direction.
            children = []
            for n, a in zip(tree[1:], leaves, strict=True):
                child = boxes.dimensions(a)
                diagram.decorate(n, a, child, False)
                children.append(child)
            context = boxes.root_box(s, {}) | dict(grid_profile=1, lane_rows=False)
            yield case(tree[0]["line"], "reftest", boxes.template(s), context=context, children=children), gap
        else:
            yield lanes_diagram.request(tree, css, 0, flush), gap


def requests(nodes, styles, ref, ref_styles, name, flush):
    def frames(tree, css):
        roots = [i for i, n in enumerate(tree) if n["parent"] == -1]
        if (not roots or roots[0] or len(roots) > 32 or
                any("image" in n or n["text"].strip(reference.SPACE) for n in tree)):
            raise ValueError("expected empty alignment samples")
        run = _inline if styles[0].get("font-size") == "0px" else _directional
        return run(tree, css, roots, flush)
    result = []
    for (left, a), (right, b) in zip(frames(nodes, styles), frames(ref, ref_styles), strict=True):
        if a != b or protocol.request(0, left) == protocol.request(0, right):
            raise ValueError("ambiguous directional alignment reference")
        left.update(reference=name, reference_case=right, property="lane-frame", frame_index=len(result),
                    alignment_frame=True, backdrop=[])
        right["property"] = "lane-frame"
        result.append(left)
    return result
