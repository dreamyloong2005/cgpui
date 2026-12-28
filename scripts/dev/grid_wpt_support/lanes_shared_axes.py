"""Compare Grid-in-lane alignment, sizing and orthogonal subgrid panels."""
import re

from . import boxes, lanes_names, reference, subgrid_panels

PATH = re.compile(r"grid-lanes/subgrid/grid-subgridded-to-grid-lanes/(?:"
                  r"alignment/(?:column|row)-subgrid-(?:alignment-in-subgridded-axis-00[12]|stretch-001)|"
                  r"(?:column|row)-subgrid-orthogonal-writing-mode-00[1-4](?:\.tentative)?)\.html")


def _matrix(tree, styles, root):
    # Both documents are complete live trees, including every lane host
    # in the independent control. A single matched sample is insufficient:
    # the matrix also checks the placement and order of all 32 cells.
    if (len(tree) != 97 or styles[0].get("display") != root or
            any(n["tag"] != "div" or n["text"].strip() or "image" in n for n in tree)):
        raise ValueError("incomplete alignment matrix")
    for i in range(1, len(tree), 3):
        if ([n["parent"] for n in tree[i:i+3]] != [0, i, i+1] or
                styles[i].get("display") != "grid-lanes" or
                not {"align-self", "justify-self"} <= styles[i+2].keys()):
            raise ValueError("invalid alignment sample")
    return lanes_names._single(tree, styles, False, matrix=True)


def _fixed(row, match, css):
    root, = css
    if (len(match) != 1 or match[0]["text"].strip() or root.get("display") != "inline-block" or
            root.keys() != {"selected", "display", "width", "height", "background-color"}):
        raise ValueError("unexpected inline-block control")
    w, h = boxes.px(root["width"]), boxes.px(root["height"])
    ink = reference.frame(root, 0, 0, w, h, [0]*4)
    if not ink or min(w, h) <= 0:
        raise ValueError("empty inline-block control")
    # An empty inline-block exports its bottom margin edge. No padding,
    # border or margin, so it coincides with the painted bottom edge.
    return row | dict(expected_rectangles=ink, expected_frame=[w, h, h])


def _inline(test, target, ref, align):
    rows = []
    for (tree, styles), (match, css) in zip(test, target, strict=True):
        a, b = tree[0], match[0]
        if a["tag"] != b["tag"] or a.get("space_before") != b.get("space_before"):
            raise ValueError("different inline panel breaks or spaces")
        if a["tag"] in ("br", "p"):
            if (len(tree) != 1 or len(match) != 1 or a["text"] != b["text"] or styles != css or
                    styles[0].keys() - reference.TEXT or
                    a["tag"] == "p" and (styles[0].get("font-size") != "0px" or
                                         styles[0].get("line-height") != "0px")):
                raise ValueError("different break or nonempty caption")
            continue
        if (a["tag"] != "div" or styles[0].get("display") != "inline-grid-lanes" or
                any(n["text"].strip() or "image" in n for n in tree+match)):
            raise ValueError("unexpected inline subgrid context")
        row = lanes_names._single(tree, styles, True)
        if align == "top" or align == "bottom":
            if (css[0].get("display") != "inline-grid" or
                    any(s.get("vertical-align") != align for s in (styles[0], css[0]))):
                raise ValueError("different inline subgrid alignments")
            row.update(reference_case=lanes_names._single(match, css, True), compare_baseline=False)
        else:
            if "vertical-align" in styles[0]:
                raise ValueError("expected baseline-aligned subgrid")
            row = _fixed(row, match, css)
        rows.append(row | dict(reference=ref, panel_index=len(rows)))
    if not rows:
        raise ValueError("empty subgrid comparison")
    return rows


def requests(nodes, styles, match, css, ref, name, flush, wrappers):
    if type(flush) is not bool or subgrid_panels._context(wrappers[0]) != subgrid_panels._context(wrappers[1]):
        raise ValueError("different lane subgrid document styles")
    if name.endswith("-axis-002.html"):
        if flush:
            raise ValueError("unexpected alignment matrix viewport")
        row, other = _matrix(nodes, styles, "inline-grid"), _matrix(match, css, "inline-grid-lanes")
        return [row | dict(reference=ref, reference_case=other, compare_baseline=True)]
    test, target = subgrid_panels._panels(nodes, styles), subgrid_panels._panels(match, css)
    if "/alignment/" in name or "-mode-004" in name:
        if not flush:
            raise ValueError("expected a flush subgrid viewport")
        align = "bottom" if "-mode-004" in name else "top" if "-axis-001" in name else None
        return _inline(test, target, ref, align)
    from . import lanes_shared_orthogonal
    return lanes_shared_orthogonal.requests(test, target, ref, flush)
