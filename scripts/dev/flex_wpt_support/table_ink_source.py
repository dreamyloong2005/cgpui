"""Send authored table CSS and brushes only. Keep intrinsic probes separate."""
from copy import deepcopy


def _nodes(node):
    yield node
    for child in node.get("children", []):
        yield from _nodes(child)


def pages(case):
    subject = case.get("layers") or [dict(ink=case["spanning"], gap=0)]
    other = case["surface"]["table"]
    split = len(subject)
    before = [case["before"], *case.get("during", [])] if "before" in case else []
    if any(len(s) != split for s in before):
        raise ValueError("invalid table phase")
    boxes = case["boxes"]
    end = split + len(other)
    if any(not b.get("measure_text") for b in boxes[end:]):
        raise ValueError("missing table text measurement")
    return (boxes[:split], subject, before), (boxes[split:end], other, []), boxes[end:]


def _root(box, layer, stages, request):
    tree, fields = deepcopy(box), []
    for node, brush in zip(_nodes(tree), layer["ink"], strict=True):
        if brush["edges"]:
            node["border_ink"], = {c for _, c in brush["edges"].values()}
        fill = brush["fill"]
        text = -1
        if label := brush.get("label"):
            rgb = label["color"]
            if label["font"].get("font-family") == "Ahem":
                if "word_0" not in node or "word_1" in node:
                    raise ValueError("invalid table Ahem run")
                node.update(glyph_r=rgb >> 16, glyph_g=(rgb >> 8) & 255, glyph_b=rgb & 255)
            elif not node.get("text_nbsp"):
                text = rgb
        behind = brush.get("behind")
        fields.extend([fill if fill is not None else -1, -1 if behind else 0, 2 if behind else 0,
                       int(brush.get("clip", False)), text])
    prefix = f"relayout {len(stages)} " if stages else ""
    inputs = " ".join(request(b).removeprefix("layout ") for b in [*stages, tree])
    return f"{layer['gap']} " + prefix + inputs + " " + " ".join(map(str, fields))


def requests(case, request):
    subject, control, probes = pages(case)
    lines = []
    caption = int(case["surface"].get("caption", False))
    for boxes, layers, stages in (subject, control):
        roots = [_root(b, layer, [s[i] for s in stages], request)
                 for i, (b, layer) in enumerate(zip(boxes, layers, strict=True))]
        if roots:
            lines.append(f"panel table {len(roots)} {caption} " + " ".join(roots))
    return lines + [request(p) for p in probes]
