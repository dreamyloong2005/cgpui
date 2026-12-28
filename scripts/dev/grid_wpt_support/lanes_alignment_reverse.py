"""Reversed stacking: native labelled lanes vs ordinary grids or flex strips."""
import re

from . import boxes, diagram, lanes_alignment, lanes_alignment_flex, lanes_series

PATH = re.compile(r"grid-lanes/alignment/(?:column-fill-reverse-justify-(?:content-002|"
                  r"items-00[23]|items-indefinite-size-002|self-(?:indefinite-size-)?001)|"
                  r"row-fill-reverse-align-content-002|"
                  r"row-fill-reverse-dense-packing-justify-items-multi-span-001)\.tentative\.html")


def _native(nodes, styles, flush):
    s = styles[0]
    direction = s.get("grid-lanes-direction")
    if (s.get("display") != "grid-lanes" or direction not in ("column fill-reverse", "row fill-reverse") or
            any(n["parent"] != 0 or n["tag"] != "item" or not n["text"].strip() for n in nodes[1:]) or
            any("image" in n for n in nodes)):
        raise ValueError("unexpected reverse alignment frame")
    # Reuse diagram's native label and orthogonal text measurement.
    # Restore the original display and both draft fields before dispatch.
    fields = {"grid-lanes-direction", "grid-lanes-pack"}
    root = {k: v for k, v in s.items() if k not in fields}
    row = diagram.request(nodes, [dict(root, display="grid"), *styles[1:]], 0, flush=flush)
    row["context"].update(grid_profile=1, lane_tree=True)
    row["declarations"] = boxes.template(s)+";"+boxes.declarations(s, fields)
    return row


def _dense(ref, styles):
    roots = [i for i, n in enumerate(ref) if n["parent"] == -1]
    if len(roots) != 4:
        raise ValueError("unexpected dense reverse gallery")
    for i in roots:
        s = styles[i]
        if s.get("margin-left") != "auto":
            continue
        # A transparent fit-content block of fixed tracks consumes
        # precisely the same end-aligned content area as a full-width
        # block with justify-content:end. Neither paints its own edges.
        if (s.get("width") != "fit-content" or
                not re.fullmatch(r"\d+px \d+px", s.get("grid-template-columns", "")) or
                "background-color" in s or any(k.startswith("border-") for k in s) or
                s.keys() & {"position", "justify-content", "direction", "column-gap", "min-width", "max-width"}):
            raise ValueError("unexpected dense auto margin")
        del s["width"]
        s.update({"margin-left": s["margin-right"], "justify-content": "end"})


def requests(nodes, styles, ref, css, name, flush):
    if flush:
        _dense(ref, css)
    else:
        headers, nodes, styles = lanes_alignment._strip_labels(nodes, styles)
        labels, ref, css = lanes_alignment._strip_labels(ref, css)
        if headers != labels:
            raise ValueError("different reverse alignment headings")
        if css[0].get("display") == "flex":
            css = lanes_alignment_flex.tracks(ref, css, flush)
    rows = []
    for (test, a, margin), (match, b, other) in zip(lanes_series._parts(nodes, styles, 0, flush),
                                                     lanes_series._parts(ref, css, 0, flush), strict=True):
        if margin != other:
            raise ValueError("different reverse gallery margins")
        row = _native(test, a, flush)
        cb = None
        if any(s.get("position") == "absolute" for s in b):
            if rows or not flush or "position" in b[0]:
                raise ValueError("unexpected absolute subject")
            cb = dict(cb_x=-other[3], cb_y=-other[0], cb_width=800, cb_height=600)
        target = diagram.request(match, b, 0, cb, flush=flush)
        target.update(property="lane-frame", reverse_labels=True)
        rows.append(row | dict(property="lane-frame", frame_index=len(rows),
                               reference=name, reference_case=target, alignment_frame=True, reverse_labels=True))
    return rows
