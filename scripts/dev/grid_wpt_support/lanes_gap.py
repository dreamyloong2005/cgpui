"""Native percentage gutters, line advances and inherited multicol gaps."""
import re

from . import boxes, diagram, glyph_paint, reference
from .reftest_header import caption

PATH = re.compile(r"grid-lanes/gap/(?:column-gaps-001|(?:row-percentage-gap|grid-lanes-gap)-00[12])\.html")
FONT = {"font-family": '"Courier New", monospace', "font-size": "25px", "line-height": "25px"}


class Digits(diagram.Diagram):
    def item(self, n, indices):
        node, style = self.nodes[n], self.styles[n]
        if node["tag"] != "item":
            return super().item(n, indices)
        if (not re.fullmatch("[1-5]", node["text"]) or self.children[n] or
                not FONT.items() <= style.items() or "background-color" not in style):
            raise ValueError("unexpected gap digit")
        indices.append(n)
        box = boxes.dimensions(style)
        box.update(glyph_paint.label(node["text"], {"font-size": "25px", "line-height": "25px"}))
        return box | dict(courier=True)


def _digits(nodes, styles, lane):
    frame = styles[0]
    display = "inline-grid-lanes" if lane else "inline-grid"
    if (frame.get("display") != display or not FONT.items() <= frame.items() or
            nodes[0]["tag"] != "grid" or nodes[0]["text"].strip()):
        raise ValueError("unexpected inline gap frame")
    css = [dict(s) for s in styles]
    css[0]["display"] = "inline-grid"
    inherited = nodes[1]["tag"] == "div"
    if inherited:
        if len(nodes) != (5 if lane else 17):
            raise ValueError("expected three-column groups")
        for j in range(1, len(nodes), 4):
            group = css[j]
            hidden = j > 1
            if (nodes[j]["parent"] != 0 or nodes[j]["text"].strip() or group.pop("column-count") != "3" or
                    not FONT.items() <= group.items() or group.get("column-gap") != (None if lane else "25px") or
                    group.pop("visibility", None) != ("hidden" if hidden else None)):
                raise ValueError("invalid multicol gap reference")
            if lane and not re.search(r"\bgap:\s*inherit;", nodes[j]["attrs"].get("style", "")):
                raise ValueError("expected inherited gap")
            # The label columns are identical in outer height and form
            # exactly one row. Item grid placement does not apply in a
            # multicolumn context. Retain hidden copies for sizing.
            group.update({"display": "grid", "grid-template-columns": "repeat(3, max-content)"})
            for k in range(j+1, j+4):
                item = css[k]
                if (nodes[k]["parent"] != j or item.get("visibility") != ("hidden" if hidden else None) or
                        any(item.get("padding-"+d) != "20px" or item.get("margin-"+d) != "3px"
                            or item.get("border-"+d+"-width") != "5px" for d in reference.SIDES)):
                    raise ValueError("unbalanced multicol gap reference")
                for key in ("grid-row-start", "align-self", "justify-self"):
                    item.pop(key, None)
    elif len(nodes) != 6 or any(n["tag"] != "item" or n["parent"] != 0 for n in nodes[1:]):
        raise ValueError("invalid gap item sequence")
    row = diagram.request(nodes, css, 0, flush=True, diagram_type=Digits)
    if lane:
        row["context"].update(grid_profile=1, lane_tree=not inherited)
        row["declarations"] = boxes.template(frame)
        inline = nodes[0]["attrs"].get("style", "")
        if inline:
            if not re.fullmatch(r"gap:\s*10px;\s*gap:\s*normal;?", inline):
                raise ValueError("unexpected authored gap")
            row["declarations"] += ";"+inline
        if inherited:
            row["context"]["inherit_column_gap"] = True
            row["to"] = "gap:inherit"
    return row


def _labels(nodes, styles, ref, css, name):
    rows = []
    def frames(tree, sheets):
        roots = [i for i, n in enumerate(tree) if n["parent"] == -1]
        for i, end in zip(roots, [*roots[1:], len(tree)], strict=True):
            if any(k.startswith("margin-") for k in sheets[i]):
                raise ValueError("unexpected gap margin")
            yield [tree[i], *(dict(n, parent=n["parent"]-i) for n in tree[i+1:end])], sheets[i:end]
    for (test, a), (match, b) in zip(frames(nodes, styles), frames(ref, css), strict=True):
        row = _digits(test, a, True)
        target = _digits(match, b, False)
        target.update(property="lane-frame", gap_labels=True)
        rows.append(row | dict(reference=name, reference_case=target, panel_index=len(rows),
                               property="lane-frame", alignment_frame=True, exact_label_frame=True, gap_labels=True))
    return rows


def _reference(nodes, styles):
    css = [dict(s) for s in styles]
    if css[1].get("grid-template-columns") != "repeat(3, 100px)":
        raise ValueError("expected three definite gap columns")
    for i, node in enumerate(nodes[2:], 2):
        s = css[i]
        if node["parent"] == 1:
            if s != {"display": "flex", "flex-direction": "column", "column-gap": "10px",
                     "row-gap": "10px", "selected": True} or node["text"].strip():
                raise ValueError("unexpected flex gap reference")
            # Fixed-width, indefinite-height flex columns. No free-space
            # distribution or shrinking in the block axis.
            del s["flex-direction"]
            s.update({"display": "grid", "grid-template-columns": "100px", "justify-items": "start"})
            continue
        if (nodes[node["parent"]]["parent"] != 1 or "height" in s or not node["text"].strip() or
                s.pop("grid-column-start") not in ("1", "2", "3")):
            raise ValueError("unexpected gap line")
        if "transform" in s:
            delta = re.fullmatch(r"translate\((-?\d+px), 0px\)", s.pop("transform"))
            if not delta or "position" in s or "left" in s:
                raise ValueError("unsupported transform on gap line")
            # Integral translation without changing the item's slot.
            s.update(position="relative", left=delta[1])
    return diagram.request(nodes, css, 1)


def requests(nodes, styles, ref, css, name, flush):
    if flush:
        return _labels(nodes, styles, ref, css, name)
    head, i = caption(nodes, styles)
    other, j = caption(ref, css)
    root = styles[i]
    if head != other or i != j or i not in (0, 1) or root.get("display") != "grid-lanes":
        raise ValueError("different gap panel captions")
    frame = {k: v for k, v in root.items() if k != "fit-tolerance"}
    row = diagram.request(nodes, [*styles[:i], dict(frame, display="grid"), *styles[i+1:]], i)
    row["context"].update(grid_profile=1, lane_tree=True)
    row["declarations"] = boxes.template(root)
    if "fit-tolerance" in root:
        row["declarations"] += ";fit-tolerance:"+root["fit-tolerance"]
    target = _reference(ref, css) if i else diagram.request(ref, css, 0)
    target.update(property="lane-frame")
    return [row | dict(reference=name, reference_case=target, property="lane-frame", alignment_frame=True,
                       exact_label_frame=bool(i))]
