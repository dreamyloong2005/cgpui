"""Wrapping of Ahem glyphs with a trailing negative inline margin."""
from . import alignment_exports, boxes, diagram, protocol, reference

NAME = "firefox-bug-1881495.html"


def _panel(nodes, styles, font, control):
    expected = ["div", "div"] if control else ["div", "div", "span"]
    if ([n["tag"] for n in nodes] != expected or
            [n["parent"] for n in nodes] != list(range(-1, len(nodes)-1)) or
            nodes[0]["text"].strip(reference.SPACE) or styles[0].get("display") != "inline-grid" or
            styles[0].get("vertical-align") != "top" or not font.items() <= styles[0].items()):
        raise ValueError("expected one top-aligned inline grid and one text item")
    mode = styles[0].get("writing-mode")
    line = font | {"selected": True}
    if mode:
        line["writing-mode"] = mode
    size = "height" if mode else "width"
    if (mode not in (None, "vertical-rl") or styles[1] != line or
            styles[0].keys()-line.keys()-reference.BORDER-{"display", "vertical-align", "justify-items", size} or
            not reference.length(styles[0].get(size, "0px")) > 0):
        raise ValueError("unexpected line metric or Grid axis")
    if control:
        if nodes[1]["text"].strip(reference.SPACE) != "X X":
            raise ValueError("expected two space-separated glyphs")
        return diagram.request(nodes, styles, 0)
    key = "margin-bottom" if mode else "margin-right"
    text = nodes[1]["text"]
    pos, = nodes[1]["offsets"]
    if (text[:pos].strip(reference.SPACE) != "X" or text[pos:].strip(reference.SPACE) or
            text[pos-1] not in reference.SPACE or nodes[2]["text"] != "X" or
            styles[2].keys() != line.keys() | {"display", key} or
            not line.items() <= styles[2].items() or styles[2]["display"] != "inline"):
        raise ValueError("unexpected text around the inline span")
    row = diagram.request([nodes[0], dict(nodes[1], text=text[:pos]+nodes[2]["text"], offsets=[])], styles[:2], 0)
    item, = row["children"]
    margin = boxes.px(styles[2][key])
    if not -item["word_1"] < margin < 0:
        raise ValueError("expected a nonzero negative advance adjustment")
    # The first glyph determines min-content. The final span's margin
    # changes the max-content advance and wrapping, not its ink width.
    item["max_content"] += margin
    item["inline_end_margin"] = margin
    return row


def requests(nodes, styles, ref, other, name, wrappers):
    font = wrappers[0][0]
    if (wrappers[0] != wrappers[1] or wrappers[0] != [font, font] or font.get("font-family") != "Ahem" or
            font.get("line-height") != font.get("font-size")):
        raise ValueError("unexpected Ahem line context")
    rows = []
    for (ns, ss), (rs, cs) in zip(alignment_exports._parts(nodes, styles, 0),
                                  alignment_exports._parts(ref, other, 0), strict=True):
        if ns[0]["tag"] == "br":
            if rs[0]["tag"] != "br" or ss != cs or ss != [font | dict(selected=True, display="inline")]:
                raise ValueError("different line breaks")
            continue
        row, control = _panel(ns, ss, font, False), _panel(rs, cs, font, True)
        if (ns[0].get("space_before") != rs[0].get("space_before") or
                protocol.request(0, row) == protocol.request(0, control)):
            raise ValueError("different line context or indistinguishable controls")
        rows.append(row | dict(property="grid-panel", reference=name, panel_index=len(rows),
                               compare_baseline=False, reference_case=control | dict(property="grid-panel")))
    return rows
