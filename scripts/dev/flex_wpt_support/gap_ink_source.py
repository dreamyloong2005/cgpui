"""Send the authored gap panel, unpositioned text probes and isolated words."""


def requests(case, request):
    box, *measures = case["boxes"]
    fields = [case["identities"][4], -1]
    atlas = []
    for item, (text, ink, fill) in zip(box["children"], case["identities"][5], strict=True):
        fields.extend([fill, -1, ink if text else -1])
        if text:
            font = {k: v for k, v in item.items() if k == "text_em" or k.startswith("text_family_")}
            for word in text.split():
                probe = dict(font, measure_text=True)
                probe.update({f"text_char_{i}": ord(c) for i, c in enumerate(word)})
                body = request(probe).removeprefix("layout -1 -1 ")
                atlas.append("panel glyph " + body + " spacing")
    if any(not b.get("measure_text") for b in measures):
        raise ValueError("invalid gap probe")
    main = "panel gap " + request(box).removeprefix("layout ") + " " + " ".join(map(str, fields))
    return [main, *map(request, measures), *atlas]
