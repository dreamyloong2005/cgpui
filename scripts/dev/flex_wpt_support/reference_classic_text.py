"""Single-line intrinsic sizing and ordering against independent Ahem runs."""
from .geometry_text import text_fields
from .position_style import px
from .reference_alignment_source import run
from .reference_classic_source import native
from .strip_classic_controls import ahem


def _single(test, target, face, em):
    wrapper, = test.roots
    ref, = target.roots
    row, = wrapper["children"]
    line, = ref["children"]
    if (wrapper["style"]["display"] != "table" or row["style"]["display"] != "flex" or
            row["style"]["width"] != "0" or ref["style"] != {"font-family": "Ahem", "display": "inline-block"}
            or line["style"] != {**ref["style"], "margin": f"{em}px 0"}):
        raise ValueError("unexpected single-line table")
    actual = row["children"]
    if "".join(c["text"] for c in actual) != line["text"]:
        raise ValueError("different concatenation")
    frames = [[0, 0, 0, 3 * em], [0, 0, 0, 3 * em]]
    x = 0
    for child in actual:
        if (child["style"]["font-family"] != "Ahem" or child["style"]["margin"] != f"{em}px 0"
                or " " in child["text"]):
            raise ValueError("expected a sequence of unbroken Ahem runs")
        w = len(child["text"]) * em
        frames.append([x, em, w, em])
        x += w
    box = dict(block_host=True, table_role=1, children=[native(row, face, em)])
    return box, frames


def _nowrap(test, target, face, em):
    root, message = test.roots
    control, other = target.roots
    item, = root["children"]
    word, = item["children"]
    label, = control["children"]
    if (message != other or word["style"] != label["style"] or word["text"] != label["text"]
            or label["style"]["font-family"] != "Ahem" or item["style"] != {"flex": "none"}
            or root["style"]["display"] != "flex" or control["style"]):
        raise ValueError("unknown intrinsic text control")
    # Anonymous inlines are one text leaf, not separate Flex boxes.
    subject = dict(item, text=word["text"], children=[], style={**word["style"], **item["style"]})
    box = native(dict(root, children=[subject]), face, em, root=True)
    return box, [[0, 0, px(root["style"]["width"]), em], [0, 0, len(label["text"]) * em, em]]


def _glyphs(node):
    result = []
    for n in node["children"]:
        if n["tag"] != "span" or len(n["text"]) != 1 or n["children"]:
            raise ValueError("expected one glyph per span")
        result.append((n["text"], n["style"]["color"]))
    return result


def _reverse(test, target, face, em):
    root, = test.roots
    ref, = target.roots
    ul, = root["children"]
    labels, = ref["children"]
    if (root["style"]["font"] != ref["style"]["font"] or root["style"]["width"] != ref["style"]["width"]
            or ul["style"]["background"] != ref["style"]["background"] or
            ref["style"]["text-align"] != "right" or ul["style"]["display"] != "flex"):
        raise ValueError("unexpected list host")
    sequence = _glyphs(labels)
    # The UA list padding is 40px. The two controls share the same list.
    width = px(ref["style"]["width"]) - 40
    if len(sequence) * em != width or len(set(sequence)) != len(sequence):
        raise ValueError("ambiguous reference sequence")
    cells = []
    frames = [[0, 0, width, em]]
    for li in ul["children"]:
        glyphs = _glyphs(li)
        start = sequence.index(glyphs[0])
        if sequence[start:start + len(glyphs)] != glyphs or li["style"]["margin"] != "0":
            raise ValueError("unmatched run")
        fields = text_fields(dict(text="".join(t for t, _ in glyphs)), {"font-family": "Ahem", "font-size": f"{em}px"})
        cells.append(dict(fields, width=px(li["style"]["width"])))
        frames.append([start * em, 0, len(glyphs) * em, em])
    available = px(root["style"]["width"]) - 40
    return dict(available_width=available, style="flex-direction:" + ul["style"]["flex-direction"], children=cells), frames


def build(test, target, face, em):
    if test.caption != target.caption or not test.ahem or not target.ahem:
        raise ValueError("different Ahem caption or stylesheet")
    if test.prose:
        if test.prose != target.prose:
            raise ValueError("different list caption")
        em = test.font_size()
        if target.font_size() != em:
            raise ValueError("different Ahem sizes")
    for doc in test, target:
        doc.resolve(em)
    builder = _reverse if test.prose else _nowrap if len(test.roots) > 1 else _single
    box, expected = builder(test, target, face, em)
    return dict(boxes=[box], expected=[expected], comparison="strip-border-boxes", **ahem(test, target, em))
