"""Fixed-size stacking alignment frames on a padded page with visible overflow."""
import re

from . import boxes, lanes_series, reference


def body_padding(styles):
    """Extract padding only for paired fixed block samples; viewport validates the rest."""
    if not styles or not styles[0].get("wrapper"):
        return None
    doc, body = styles[0]["wrapper"]
    fields = ["padding-"+side for side in reference.SIDES]
    if not body.keys() & set(fields):
        return None
    if any(not re.fullmatch(r"\d+px", body.get(k, "")) for k in fields):
        raise ValueError("expected four integer body padding edges")
    styles[0]["wrapper"] = [doc, {k: v for k, v in body.items() if k not in fields}]
    return tuple(boxes.px(body[k]) for k in fields)


def requests(nodes, styles, ref, ref_styles, name, padding, build, caption):
    # Body padding keeps negative overflow visible. Only fixed frames
    # with no collapsing adjacent margins can be compared individually.
    top, right, bottom, left = padding
    for tree, css, display in ((nodes, styles, "grid-lanes"), (ref, ref_styles, "grid")):
        roots = [i for i, n in enumerate(tree) if n["parent"] == -1]
        if len(roots) < 2:
            raise ValueError("expected consecutive padded alignment frames")
        for i in roots:
            s = css[i]
            if (s.get("display") != display or s.keys() & {"margin-top", "margin-left", "margin-right",
                    "position", "box-sizing", "min-width", "max-width", "min-height", "max-height"} or
                    any(not re.fullmatch(r"\d+px", s.get("padding-"+side, "0px"))
                        for side in reference.SIDES) or
                    any(not re.fullmatch(r"[1-9]\d*px", s.get(k, "")) for k in boxes.SIDES)):
                raise ValueError("expected unpositioned fixed padded alignment frame")
    result = lanes_series.requests(nodes, styles, ref, ref_styles, name, False, build, caption)
    # The surrounding viewport validator required the UA's 8px margins.
    x, y = left+8, top+8
    for case in result:
        dims = []
        for request in (case, case["reference_case"]):
            ctx = request["context"]
            dims.append(tuple(ctx[k] + sum(ctx.get(edge+"_"+s, 0) for edge in ("padding", "border")
                                            for s in sides) for k, sides in boxes.SIDES.items()))
        w, h = dims[0]
        if (dims[0] != dims[1] or not all(float(v).is_integer() for v in dims[0]) or
                x+w+right+8 > 800 or y+h+bottom+8 > 600):
            raise ValueError("different or clipped padded frames")
        case.update(alignment_frame=True, alignment_origin=(x, y), alignment_size=(w, h))
        y += h + case["frame_margins"][2]
    return result
