"""Validate table rows before translating explicit em-sized line boxes."""
from .geometry_dimensions import pixels


def row_runs(nodes, styles, children, lines, read_lines):
    for i, node in enumerate(nodes):
        if node["tag"] != "table" or not node.get("zero_spacing"):
            continue
        parts = children.get(i, ())
        if not any(nodes[k]["tag"] == "tr" for k in parts):
            continue
        if not styles[i].get("selected") or not any("data-offset-" in key for key in node["attrs"]):
            continue
        vertical = styles[i].get("writing-mode", "horizontal-tb") != "horizontal-tb"
        if any(nodes[j]["tag"] not in ("tr", "caption") for j in parts):
            raise ValueError("unsupported table group")
        node["table_series"] = True
        for j in parts:
            part = nodes[j]
            if part["tag"] == "caption":
                # The block dimension is fixed. Text cannot change it, and
                # only the table and sibling cross offsets are observed.
                axis = "width" if vertical else "height"
                if (children.get(j) or not styles[j].get(axis, "").endswith("px") or
                        any(k.startswith("data-") for k in part["attrs"])):
                    raise ValueError("intrinsic or measured caption")
                part["text"] = ""
                continue
            for cell in children.get(j, ()):
                td, style = nodes[cell], styles[cell]
                if td["tag"] != "td" or style.get("display") != "table-cell":
                    raise ValueError("expected table cell")
                if not children.get(cell):
                    if td["text"].strip() or style.get("vertical-align") != "middle":
                        raise ValueError("unsupported empty-cell alignment")
                    continue
                if "vertical-align" in style:
                    raise ValueError("expected baseline cell")
                css = list(styles)
                css[cell] = dict(style, display="block")
                count = read_lines(nodes, css, children[cell], cell)
                if not count:
                    raise ValueError("non-atomic cell content")
                lines[cell] = count
                td.update(text="", cell_atoms=dict(cell_atom_lines=count, cell_atom_em=pixels(style["font-size"])))
