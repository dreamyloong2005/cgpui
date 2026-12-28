"""Shared card rows versus independently wrapped, visibility-sized controls."""
import re

from . import cascade, diagram, protocol, reference, viewport
from .reftest_sources import fixture_input

FONT = {"font-family", "font-size", "line-height", "font-weight", "color"}
INLINE = (FONT | {"selected", "box-sizing", "display", "visibility"} |
          {f"border-{side}-color" for side in reference.SIDES})


def _text(nodes, css, i, children):
    style = css[i]
    text = nodes[i]["text"]
    words = len(text.split())
    if children[i]:
        span, = children[i]
        inline = css[span]
        suffix = nodes[span]["text"]
        if (nodes[span]["tag"] != "span" or nodes[i].get("offsets") != [len(text)] or children[span] or
                inline.keys()-INLINE or inline.get("display") != "inline" or inline.get("visibility") != "hidden" or
                any(style.get(k) != inline.get(k) for k in FONT) or
                text and not (suffix[:1].isspace() or text[-1:].isspace())):
            raise ValueError("expected a hidden suffix at a word boundary")
        text += suffix
    if not text.strip(reference.SPACE):
        return {}
    text = re.sub(r"[ \t\n\r\f]+", " ", text.strip(reference.SPACE))
    em = reference.length(style.get("font-size", "16px"))
    if (len(text) > 128 or not re.fullmatch(r"[A-Za-z0-9]+[.,]?(?: [A-Za-z0-9]+[.,]?)*", text) or
            style.get("font-family") != "monospace" or style.get("font-weight") not in (None, "700") or
            em != reference.length(style.get("line-height", "0px")) or not 0 < em <= 128):
        raise ValueError("unexpected card text")
    run = dict(paint_label=True, text_em=em, line_height=em, monospace=True, visible_words=words,
               label_bold=style.get("font-weight") == "700", visibility_hidden=style.get("visibility") == "hidden")
    run.update({f"text_char_{j}": ord(c) for j, c in enumerate(text)})
    ink = reference.color(style.get("color", "rgb(0, 0, 0)"))
    if not ink:
        raise ValueError("transparent card text")
    diagram.put_color(run, "ink", ink)
    return run


def _paragraph(nodes, css, children, i, style):
    # A single paragraph's vertical margins cannot collapse through
    # positive padding. Add them to the content inset, not the outer edge.
    p, = children[i]
    if (nodes[i]["text"].strip(reference.SPACE) or nodes[p]["tag"] != "p" or
            css[p].keys()-FONT-{"selected", "visibility", "box-sizing", "margin-top", "margin-bottom"} or
            style.get("visibility") != css[p].get("visibility")):
        raise ValueError("unsupported card paragraph")
    for edge in ("top", "bottom"):
        inset = reference.length(style.get("padding-"+edge, "0px"))
        margin = reference.length(css[p].get("margin-"+edge, "0px"))
        if inset <= 0 or margin < 0:
            raise ValueError("collapsing card paragraph margins")
        style["padding-"+edge] = f"{inset+margin}px"
    return _text(nodes, css, p, children)


def _request(doc, css):
    nodes = doc["nodes"]
    html, body = css[0]["wrapper"]
    width = body.get("width")
    if (not width or reference.length(width) <= 0 or
            html.get("box-sizing") != body.get("box-sizing") or html.get("box-sizing") != "border-box"):
        raise ValueError("expected a fixed card viewport")
    css[0]["wrapper"] = [{k: v for k, v in s.items() if k not in drop} for s, drop in
                          ((html, {"box-sizing"}), (body, {"box-sizing", "width"}))]
    if viewport.origin(css, diagram=True) is not True:
        raise ValueError("expected zero card margins")
    links = [[] for _ in nodes]
    for i, n in enumerate(nodes):
        if n["parent"] >= 0:
            links[n["parent"]].append(i)
        elif i:
            raise ValueError("multiple card roots")
    tree, styles, labels = [], [], []

    def append(i, parent):
        n, s = nodes[i], dict(css[i])
        if s.keys() & {"writing-mode", "direction", "position"} or s.get("box-sizing") != "border-box":
            raise ValueError("unexpected card writing mode or sizing")
        index = len(tree)
        tree.append(dict(n, text="", parent=parent))
        styles.append(s)
        if s.get("display") == "grid":
            if n["tag"] != "div" or n["text"].strip(reference.SPACE):
                raise ValueError("expected an ordinary card grid")
            if s.pop("visibility", None) == "hidden":
                if s.keys() & reference.BORDER:
                    raise ValueError("unexpected hidden grid border")
                s.pop("background-color", None)
            if i:
                labels.append({})
            for j in links[i]:
                append(j, index)
            return
        if n["tag"] == "div":
            run = _paragraph(nodes, css, links, i, s)
        elif n["tag"] in ("h2", "footer", "item"):
            run = _text(nodes, css, i, links)
        else:
            raise ValueError("unexpected card child")
        if (not run and "visibility" in s) or s.get("font-weight") not in (None, "700"):
            raise ValueError("unexpected hidden card box")
        s.pop("visibility", None)
        s.pop("font-weight", None)
        labels.append(run)

    append(0, -1)
    row = diagram.request(tree, styles, 0, parent={"width": width})
    def walk(items):
        for item in items:
            yield item
            yield from walk(item.get("children", []))
    for item, run in zip(walk(row["children"]), labels, strict=True):
        item.update(run)
    return row


def pair(grid, name, ref, browser):
    docs = [fixture_input(p, grid, False) for p in (name, ref)]
    css = cascade.computed_styles(docs, browser)
    if css[0][0]["wrapper"] != css[1][0]["wrapper"]:
        raise ValueError("different card viewports")
    row, other = (_request(d, s) for d, s in zip(docs, css, strict=True))
    if protocol.request(0, row) == protocol.request(0, other):
        raise ValueError("indistinguishable card diagrams")
    return row | dict(reference=ref, reference_case=other)
