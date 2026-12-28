"""Ask for all four subpixel variants of each unpositioned source word."""


def atlases(probes, request):
    for label in probes:
        if not label.get("measure_text") or not label.get("text_label"):
            raise ValueError("missing isolated stack label")
        font = {k: v for k, v in label.items() if k.startswith(("text_char_", "text_family_")) or
                k in ("label_bold", "text_em", "sans_serif", "measure_text")}
        yield "panel glyph " + request(font).removeprefix("layout -1 -1 ") + " atlas"
