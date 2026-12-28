"""Build two independent page streams. Only the subject gets mutations."""
from copy import deepcopy


def _nodes(node):
    yield node
    for child in node.get("children", []):
        yield from _nodes(child)


def _paint(box, layer, labels):
    tree, brushes, fields = deepcopy(box), deepcopy(layer["ink"]), []
    for node, brush in zip(_nodes(tree), brushes, strict=True):
        rgb = brush["fill"]
        if rgb is not None and (not isinstance(rgb, int) or not 0 <= rgb <= 0xffffff):
            raise ValueError("invalid pair color")
        if brush["edges"]:
            node["border_ink"], = {c for _, c in brush["edges"].values()}
        if brush.get("bitmap"):
            if labels or "image_width" not in node or brush["source"] != "blank-canvas":
                raise ValueError("unknown paired image")
            if rgb is not None:
                node["image_background"] = rgb
            rgb = None
        if "word" in brush:
            if labels or any(k.startswith(("padding_", "margin_", "border_")) for k in node):
                raise ValueError("unsupported Ahem clip")
            fg = brush["word_color"]
            node.update(glyph_r=fg >> 16, glyph_g=(fg >> 8) & 255, glyph_b=fg & 255)
            if brush.get("clip"):
                node.update(clip_word=True)
            brush.update(glyphs=[fg])
        if labels:
            node["run_ink"] = 0
            if brush.get("clip") or isinstance(brush.get("font"), list) and brush["font"][3]:
                raise ValueError("unsupported label paint")
        fields.extend([rgb if rgb is not None else -1, 0, 2 if node.get("relative_container") else 0,
                       int(brush.get("clip", False) and not brush.get("bitmap"))])
    return tree, brushes, fields


def pages(case):
    layers = case["layers"]
    n = len(layers)
    before = [case["before"], *case.get("during", [])] if "before" in case else []
    if any(len(s) != n for s in before):
        raise ValueError("lost paired layout phase")
    yield case["boxes"][:n], layers, before
    yield case["boxes"][n:], case["surface"]["paired"], []


def labels(layers):
    return any("text" in item and "word" not in item for layer in layers for item in layer["ink"])


def trees(boxes, layers, before):
    if not boxes:
        raise ValueError("missing paired root")
    glyphs = labels(layers)
    for i, (box, layer) in enumerate(zip(boxes, layers, strict=True)):
        root, ink, fields = _paint(box, layer, glyphs)
        snapshots = [_paint(b[i], layer, glyphs)[0] for b in before]
        yield [*snapshots, root], ink, fields


def requests(case, request):
    lines = []
    for boxes, layers, before in pages(case):
        roots = []
        for treeset, _, fields in trees(boxes, layers, before):
            body = " ".join(request(t).removeprefix("layout ") for t in treeset)
            prefix = f"relayout {len(before)} " if before else ""
            roots.append(prefix + body + " " + " ".join(map(str, fields)))
        if labels(layers):
            placements = [f"{l['gap']} {l.get('align_right', 0)} {q}" for l, q in zip(layers, roots, strict=True)]
            lines.append(f"panel paired {len(roots)} " + " ".join(placements))
        else:
            lines.extend("paint observed " + q for q in roots)
    return lines
