"""Order by whole inline-block groups; independent adjacent inline and text controls."""
from .position_style import edges, px
from .reference_alignment_source import run
from .reference_classic_source import available, native
from .reference_strips_source import length
from . import classic_ink_control, strip_classic_controls


def _order(test, target, host, other, face, em):
    width = available(target, other)
    if (host["style"] != {**other["style"], "display": "flex"} or
            other["style"]["border"] != "1px solid black" or not host["children"]):
        raise ValueError("mismatched ordered wrapper")
    by_words, x, height = {}, 1, 0
    for ref in other["children"]:
        css = ref["style"]
        if css["display"] != "inline-block" or css["border"] != "1px solid black":
            raise ValueError("unknown ordered group")
        mt, mr, mb, ml = edges(css, "margin").values()
        left, top = x + ml, 1 + mt
        words, j, h = [], left + 1, 0
        for label in ref["children"]:
            style = label["style"]
            if style["display"] != "inline-block":
                raise ValueError("not an inline label")
            t, r, b, l = edges(style, "margin").values()
            w, size = px(style["width"]), length(style["height"])
            words.append([j + l, top + 1 + t, w, size])
            h = max(h, size + t + b)
            j += l + w + r
        group = [left, top, j - left + 1, h + 2]
        by_words[tuple(n["text"] for n in ref["children"])] = (ref, [group, *words])
        height = max(height, mt + h + 2 + mb)
        x = j + 1 + mr
    if x + 1 > width:
        raise ValueError("reference groups wrap")
    frames = [[0, 0, width, height + 2]]
    for subject in host["children"]:
        control, stack = by_words.pop(tuple(n["text"] for n in subject["children"]))
        if (subject["style"]["background"] != control["style"]["background"] or
                any(a["style"] != b["style"] for a, b in zip(subject["children"], control["children"], strict=True))):
            raise ValueError("different nested paint or dimensions")
        frames.extend(stack)
    if by_words:
        raise ValueError("missing ordered group")
    box = dict(native(host, face, em, True), available_width=available(test, host))
    return dict(boxes=[box], expected=[frames], comparison="strip-border-boxes",
                **strip_classic_controls.words(host, target, frames))


def _stretch(test, target, host, face, em):
    block, label = target.roots
    a, b, c = host["children"]
    css, ref = host["style"], block["style"]
    if (css["align-items"] != "stretch" or css["background"] != ref["background"] or
            a["text"] != label["text"] or label["style"] != {"display": "inline-block"} or
            b.get("text") or not c["text"] or b["style"] != c["style"] or css["background"] != "black"):
        raise ValueError("different stretch reference")
    w, h = px(ref["width"]), px(ref["height"])
    size = px(b["style"]["width"])
    # The only visible label starts immediately below the reference block.
    frames = [[0, 0, w, h], [0, h, size, 0], [size, 0, size, h], [2 * size, 0, size, h]]
    return dict(boxes=[native(host, face, em, True)], expected=[frames], comparison="strip-border-boxes",
                **strip_classic_controls.words(host, target, frames))


def build(test, target, face, em):
    for doc in test, target:
        doc.resolve(em)
    host, = test.roots
    if len(target.roots) == 2:
        return _stretch(test, target, host, face, em)
    other, = target.roots
    if host.get("text"):
        if (host["text"] != other["text"] or other["style"]["display"] != "inline-block" or
                host["style"]["display"] != "inline-flex" or
                other["style"]["background"] != host["style"]["background"]):
            raise ValueError("different inline control")
        probe = dict(measure_text=True, **run(other, face, em))
        return dict(boxes=[native(host, face, em, True), probe], expected="inline", comparison="classic-inline-run",
                    **classic_ink_control.attach(host, other))
    return _order(test, target, host, other, face, em)


def compare(case, results):
    actual, probe = results
    (x, y, w, h), = probe
    goal = [[0, 0, w, h], [0, 0, w, h]]
    return dict(status="passed" if not x and not y and w > 0 and h > 0 and actual == goal else "failed",
                control=goal, actual=actual, probe=probe)
