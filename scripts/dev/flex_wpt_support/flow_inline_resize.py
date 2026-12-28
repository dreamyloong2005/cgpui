"""One retained width mutation around a baseline-aligned inline flex."""
from copy import deepcopy
import re

from .geometry_boxes import native_box, pixels
from .geometry_text import text_fields
from .square_boxes import _paint


def change(doc):
    code, = doc.scripts
    code = re.sub(r"/\*.*?\*/", "", code, flags=re.S)
    script = (r'\s*function\s+test\(\)\s*\{\s*let\s+(\w+)\s*=\s*document\.getElementById\("([\w-]+)"\);'
              r'\s*\1\.offsetTop;\s*\1\.style\.width\s*=\s*"(\d+px)";\s*\}\s*')
    step = re.fullmatch(script, code)
    if not step or doc.document_attrs.get("body") != {"onload": "test()"}:
        raise ValueError("expected an onload resize after a layout flush")
    final = deepcopy(doc.panel)
    target, = [n for n in final["nodes"] if n["attrs"].get("id") == step[2]]
    if target["parent"] != -1:
        raise ValueError("only the outer width may change")
    target["style_changes"] = [["width", step[3]]]
    return final


def _run(value, style, anonymous=False):
    if not re.fullmatch("[A-Za-z]+", value):
        raise ValueError("expected an unbroken inline word")
    font = {k: style[k] for k in ("font-size", "font-family")}
    fields = text_fields(dict(text=value), font)
    if anonymous:
        fields["text_anonymous"] = True
    return fields, dict(text=value, font=font, fill=None, edges={})


def _panel(doc, styles):
    root, atom, small, end = doc["nodes"]
    host, outer, inner, block = styles
    if ([n["parent"] for n in doc["nodes"]] != [-1, 0, 1, 1] or atom["text"].strip() or
            host.get("display", "block") != "block" or outer.get("display") != "inline-flex" or
            inner.get("display") != "flex" or block.get("display", "block") != "block" or
            any(n["tag"] != "div" for n in doc["nodes"])):
        raise ValueError("unexpected inline hierarchy")
    at, = root["offsets"]
    if not root["text"][at-1].isspace() or root["text"][at:].strip():
        raise ValueError("expected a single collapsed space before the atom")
    word = root["text"][:at].strip()
    run, prefix = _run(word, host)
    run["text_char_" + str(len(word))] = 32
    row = native_box(dict(root, text=""), host, {}, True)
    flex = native_box(atom, outer, host, False)
    item = native_box(dict(small, text=""), inner, outer, False)
    child, label = _run(small["text"], inner, anonymous=True)
    last, suffix = _run(end["text"], block)
    item.update(children=[child])
    flex.update(children=[item, last])
    row.update(block_host=True, inline_em=pixels(host["font-size"]), children=[run, flex])
    items = [_paint(host, None), prefix, _paint(outer, None), _paint(inner, None), label, suffix]
    for i, p in zip(items, [-1, 0, 0, 2, 3, 2], strict=True):
        i.update(parent=p)
    return row, dict(ink=items, gap=0)


def build(docs, css):
    initial, final, reference = [_panel(d, s) for d, s in zip(docs, css, strict=True)]
    if initial[0]["width"] == final[0]["width"]:
        raise ValueError("no change in inline size")
    return dict(comparison="paired-native-boxes-and-ink", before=[initial[0]],
                surface=dict(paired=[reference[1]]),
                boxes=[final[0], reference[0]], layers=[final[1]], expected=[deepcopy(reference[1])])
