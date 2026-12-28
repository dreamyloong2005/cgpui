"""Decorations of single-line, reordered inline, and wrapped solid controls."""
from .generated_ink_source import describe
from .square_brushes import color


def blocks(test, target, plans):
    controls = []
    for items, plan in zip(describe(target), plans, strict=True):
        if plan["side"] == "collapsed":
            # The control has two transparent zero-width baseline struts.
            # Their measurements determine strip height, not visible ink.
            items = [items[0], *(items[i] for i in plan["target"])]
        controls.append(items)
    return dict(surface=dict(generated=describe(test)), generated_controls=controls)


def _plain(text="", split=False):
    item = dict(fill=None, edge=None, ink=0, order=0)
    if text.strip():
        item.update(text=text, split=split)
    return item


def phrases(block, words, order, flex):
    items = [_plain()] if flex else [_plain(), _plain()]
    for text, child in zip(words, block["children"], strict=True):
        items.append(_plain(text, not child.get("text_anonymous")))
    # Parsing has required visible phrases to be unique. The literal
    # control orders them independently of the Flex order property.
    names = [w for w in words if w.strip()]
    controls = [_plain(w) for w in order]
    for cell in controls:
        if cell.get("text"):
            cell["slot"] = names.index(cell["text"])
    return dict(surface=dict(generated=[items]), generated_controls=[controls])


def _colors(doc, styles, start, gaps=False):
    result = []
    for i, (node, css) in enumerate(zip(doc.nodes[start:], styles[start:], strict=True)):
        if gaps and i > 1:
            result.append(_plain())
        item = _plain(node["text"] if i else "")
        item.update(fill=color(css.get("background-color")), ink=color(css.get("color", "rgb(0, 0, 0)")))
        if i and not start:
            # A solid reference needs no isolated lettering. Still require
            # the real glyphs and compare their coverage on the source side.
            item["solid"] = True
        result.append(item)
    return result


def colored(a, b, test, target, start):
    source = _colors(a, test, start, gaps=bool(start))
    return dict(surface=dict(generated=[source]), generated_controls=[_colors(b, target, start)])
