"""A button Grid's ::first-letter cannot style its nested or anonymous item."""
from hashlib import sha256
import math
import re

from . import boxes, cascade, first_text, glyph_paint, layout_grid_model, reference, viewport
from .parsing_cases import case

NAME = "grid-model/grid-container-ignores-first-letter-002.html"
REF = NAME.replace(".html", "-ref.html")
_DIGEST = {NAME: "3099b600b342db65646057c3e9144542ab2dc8a674e784e7fa1972f3b5a6b5df",
           REF: "13707c82274162f8f4bc7c7c529e51ccfc1a1f00763a31d63b9bb2985ef22d6d"}


def _source(grid, name):
    path = grid / name
    if sha256(path.read_bytes()).hexdigest() != _DIGEST.get(name):
        raise ValueError("unreviewed button diagram")
    doc = layout_grid_model.ButtonDocument(path, grid)
    if doc.executable or doc.stack or doc.special or doc.loose_text:
        raise ValueError("unexpected button content")
    return dict(selector="*", css="\n".join(doc.css), nodes=doc.nodes, check_wrapper=True)


def _button(doc, css, nested):
    nodes, frame = doc["nodes"], css[0]
    if (frame.get("wrapper") != [{}, {}] or viewport.origin(css, diagram=True) is not False or
            nodes[0]["tag"] != "button" or frame.get("display") != "grid" or
            frame.get("box-sizing") != "border-box" or frame.get("text-align") != "center" or
            frame.get("font-family") != "Arial" or
            any(s.get("font-size") != frame.get("font-size") or s.get("font-family") != frame["font-family"]
                or s.get("text-align") != "center" for s in css)):
        raise ValueError("unexpected Grid button style")
    em = boxes.px(frame["font-size"])
    ctx = dict(em=em, nested=nested, ink_r=0, ink_g=0, ink_b=0)
    for side in reference.SIDES:
        if frame.get(f"border-{side}-style") != "outset":
            raise ValueError("unexpected button chrome")
        ctx[f"padding_{side}"] = boxes.px(frame["padding-"+side])
        ctx[f"border_{side}"] = boxes.px(frame[f"border-{side}-width"])
    if nested:
        letter, = re.findall(r"button::first-letter\s*\{\s*color:\s*(\w+)\s*}", doc["css"])
        if ([n["parent"] for n in nodes] != [-1, 0, 1] or any(n["tag"] != "span" for n in nodes[1:]) or
                css[1].get("display", "block") != "block" or css[2].get("display") != "inline" or
                any(n["text"].strip(reference.SPACE) for n in nodes[:2])):
            raise ValueError("expected a blockified span wrapping an inline span")
        ctx.update(first_text._ink("grid_letter_", letter))
        ctx["span_offset"], = nodes[0]["offsets"]
    elif len(nodes) != 1 or doc["css"]:
        raise ValueError("expected anonymous button text")
    runs = first_text._runs([(nodes[-1]["text"], False, None)])
    return case(nodes[0]["line"], "reftest", boxes.template(frame), "model-button", context=ctx,
                underlying=nodes[0]["text"], to=nodes[-1]["text"], children=[dict(b, text_em=em) for b in runs])


def pair(grid, name, ref, browser):
    if name != NAME or ref != REF:
        raise ValueError("unexpected button reference")
    a, b = (_source(grid, n) for n in (name, ref))
    actual, control = cascade.computed_styles([a, b], browser)
    if actual[0] != control[0]:
        raise ValueError("different native button chrome")
    return _button(a, actual, True) | dict(reference=ref, reference_case=_button(b, control, False))


def compare(row, data, refs):
    # UA chrome is the same function of the outer rectangle on both
    # sides. Check that rectangle exactly, then compare all interior ink.
    if len(refs) != 1 or refs[0][0] != "ok":
        return dict(status="failed", error="missing button reference")
    left, _, ink = data.partition("|")
    right, _, target = refs[0][1].partition("|")
    try:
        width, height = map(float, left.split())
        if left != right or not (0 < width <= 784 and 0 < height <= 584 and math.isfinite(width+height)):
            raise ValueError
    except ValueError:
        return dict(status="failed", error="invalid or unequal button frames")
    return glyph_paint.compare(row, ink, [("ok", target)]) | dict(button_size=[width, height])
