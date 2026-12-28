"""Extract the two decorations separately and index the control's visible words."""
from .panel_colors import color
from .position_style import SIDES
from .reference_alignment_source import FONT, extent, geometry, run


def _brush(node):
    css = node["style"]
    host = geometry(css)
    widths = [host["border_" + side] for side in SIDES]
    if any(widths) and (css.get("border") != "0px dotted black" or
                        len(set(widths)) > 1 and any(widths[i] for i in (0, 1, 3))):
        raise ValueError("unsupported inline border")
    return dict(fill=color(css["background"]), edge=0 if any(widths) else -1, widths=widths)


def source(node):
    items = [node] if node.get("text") else node["children"]
    return dict(_brush(node), visible=["visibility" not in i["style"] for i in items])


def control(node, plan, body, family, em):
    if plan.get("atomic"):
        runs = [node] if node.get("text") else node["children"]
        mapped = enumerate(runs)
    else:
        groups = node["children"] if node["style"]["display"] == "inline-flex" else [node]
        mapped = ((i, child) for (_, cells), group in zip(plan["groups"], groups, strict=True)
                  for (i, _), child in zip(cells, group["children"], strict=True))
    items = [None] * plan["count"]
    for i, child in mapped:
        style = {k: v for k, v in body.items() if k in FONT}
        style.update(child["style"])
        fields = run(dict(child, style=style), family, em)
        item = dict(text=child["text"], height=fields.get("line_height"))
        if "text_em" not in fields:
            # In the pinned Ahem file, the b..j outlines each fill one em.
            if len(item["text"]) != 1 or item["text"] not in "bcdefghij" or fields["word_0"] != item["height"]:
                raise ValueError("unsupported Ahem baseline glyph")
            item["ahem"] = fields["word_0"]
        if style.get("position") == "absolute":
            host = geometry(node["style"])
            item["absolute"] = [extent(host, side) for side in ("left", "top")]
        items[i] = item
    return dict(_brush(node), items=items)
