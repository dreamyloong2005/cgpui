"""Normal flow controls, not a second calculation of the subject's Flex layout."""
from .geometry_boxes import EDGES
from .square_flow import _proxy


def prepare(doc, styles):
    first, nodes = doc["start"], doc["nodes"]
    if all(n["parent"] != -1 or styles[i].get("display", "block") != "block" or "writing-mode" in styles[i]
           for i, n in enumerate(nodes) if i >= first):
        return doc, styles
    if not doc.get("control"):
        raise ValueError("unexpected block test root")
    html, body = styles[0].get("wrapper", [{}, {}])
    out, css, ids = nodes[:first], styles[:first], {}
    for i in range(first, len(nodes)):
        node, props = nodes[i], dict(styles[i])
        p = node["parent"]
        if p == -1:
            if props.get("display", "block") != "block" or html:
                raise ValueError("mixed or styled block control")
            if props.get("position") == "absolute":
                if (any(props.pop(side, None) != "0px" for side in EDGES) or
                        body.get("position") != "relative" or {"width", "height"} & props.keys()):
                    raise ValueError("not an inset-filling block")
                props.update(width=body["width"], height=body["height"])
            elif body:
                raise ValueError("unknown control containing block")
            # The proxy is the ordinary full-width block. Compare the
            # unpainted block's text at its own measured inline advance,
            # not at the unused width of the containing block.
            bare = node["text"].strip() and props.keys() <= {"selected", "wrapper"}
            outer, props = _proxy(props)
            if bare:
                props = {}
                node = dict(node, standalone_label=True)
            if not out:
                outer["wrapper"] = [html, body]
            if "width" in body:
                outer["width"] = body["width"]
            p = len(out)
            out.append(dict(tag="div", parent=-1, attrs={}, text=""))
            css.append(outer)
        else:
            p = ids[p]
            if node["text"].strip() and props.keys() <= {"background-color", "selected", "height"}:
                # The text measurement leaf stands in for a block (not
                # an atomic inline); an undecorated auto block fills it.
                props["width"] = "100%"
        ids[i] = len(out)
        out.append(dict(node, parent=p))
        css.append(props)
    return dict(doc, nodes=out), css
