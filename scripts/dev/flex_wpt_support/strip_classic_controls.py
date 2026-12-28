"""Fixed Ahem cells and default-face inline controls; no subject placements."""
import re
from .position_style import px
from .strip_nested_styles import appearance, brushes, placed, walk


def _word(text, style, em):
    if not re.fullmatch(r"[A-Za-oq-z]+(?: [A-Za-oq-z]+)*", text):
        raise ValueError("not a full-em Ahem run")
    ink = style.get("color", "black")
    y = px(style.get("margin", "0").split()[0])
    return [([m.start()*em, y, len(m[0])*em, em], (ink, {})) for m in re.finditer("[^ ]+", text)]


def ahem(test, target, em):
    origin = [8, 8]
    root, ref = test.roots[0], target.roots[0]
    if test.prose:
        # Isolate the content area after the common UA padding on both lists.
        origin[0] += 40
        ul, = root["children"]
        labels, = ref["children"]
        subject = [dict(paint=appearance(ul))]
        for li in ul["children"]:
            subject.append(dict(paint=appearance(li), cells=[n["style"]["color"] for n in li["children"]]))
        spans = labels["children"]
        if not all(re.fullmatch("[A-Z]", n["text"]) for n in spans):
            raise ValueError("unsupported colored Ahem shape")
        layers = [([0, 0, len(spans)*em, em], appearance(ref))]
        layers += [([i*em, 0, em, em], (n["style"]["color"], {})) for i, n in enumerate(spans)]
    else:
        item, = root["children"]
        label, = ref["children"]
        layers = _word(label["text"], label["style"], em)
        if len(test.roots) > 1:
            word, = item["children"]
            subject = [dict(paint=appearance(root)), dict(paint=appearance(item), glyph=word["style"]["color"],
                                                        runs=len(word["text"].split()))]
        else:
            subject = brushes(root)
            for brush, n in zip(subject[2:], item["children"], strict=True):
                brush["glyph"] = n["style"].get("color", "black")
                brush["runs"] = len(n["text"].split())
    return dict(flow=dict(origin=origin, gaps=[0], size=[800, 600]), strip_controls=[layers],
                surface=dict(strips=True, nested=[subject]))


def words(host, target, frames):
    subject = brushes(host)
    for brush, n in zip(subject, walk(host), strict=True):
        if n.get("text"):
            brush["word"] = n["text"]
    if len(target.roots) == 2:
        block, label = target.roots
        layers = placed([block], frames[:1])
        labels = [[label["text"], 0, px(block["style"]["height"])]]
    else:
        # The independent inline groups have already been associated with
        # their reference positions by text identity, not index in the test.
        other, = target.roots
        groups = {tuple(n["text"] for n in g["children"]): g for g in other["children"]}
        nodes = [other]
        for group in host["children"]:
            nodes.extend(walk(groups.pop(tuple(n["text"] for n in group["children"]))))
        layers = placed(nodes, frames)
        labels = [[n["text"], x, y] for n, (x, y, _, _) in zip(nodes, frames, strict=True) if n.get("text")]
    return dict(surface=dict(nested=[subject]), row_controls=[dict(layers=layers, labels=labels)])
