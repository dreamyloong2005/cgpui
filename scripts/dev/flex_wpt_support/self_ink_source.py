"""Input-only color attributes and isolated unpositioned word probes."""


def _nodes(box):
    yield box
    for child in box.get("children", []):
        yield from _nodes(child)


def _word(box, word, request):
    font = {k: v for k, v in box.items() if k.startswith("text_family_") or
            k in {"text_em", "italic", "sans_serif", "monospace", "courier", "label_bold"}}
    if not font.get("text_em"):
        raise ValueError("missing isolated word typeface")
    probe = dict(font, measure_text=True)
    probe.update({f"text_char_{i}": ord(c) for i, c in enumerate(word)})
    return "panel glyph " + request(probe).removeprefix("layout -1 -1 ") + " spacing"


def requests(case, request):
    panels = case["surface"]["self"]
    lines, probes = [], []
    for tree, items in zip(case["boxes"][:len(panels)], panels, strict=True):
        fields = []
        for item, node in zip(items, _nodes(tree), strict=True):
            fields.extend([item["fill"], item["edge"]])
            for word in item.get("text", "").replace("\0", " ").split():
                probes.append(_word(node, word, request))
        lines.append("panel self " + request(tree).removeprefix("layout ") + " " + " ".join(map(str, fields)))
    measures = case["boxes"][len(panels):]
    if any(not b.get("measure_text") for b in measures):
        raise ValueError("unverified self-alignment probe")
    return lines + list(map(request, measures)) + probes
