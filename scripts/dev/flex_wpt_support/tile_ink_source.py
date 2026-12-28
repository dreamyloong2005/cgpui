"""Send only test-side tile colors, alignments and unpositioned digit probes."""
from .position_style import PALETTE


def _paint(fill, stroke):
    return [fill if fill is not None else -1, PALETTE[stroke.split()[2]] if stroke else -1]


def requests(case, request):
    panels, probes = [], []
    for box, host, keys in zip(case["boxes"], case["surface"]["tiles"], case["identities"], strict=True):
        fields = _paint(*host)
        for item, (label, fill, stroke, css) in zip(box["children"], keys, strict=True):
            fields.extend(_paint(fill, stroke))
            if not label:
                fields.extend([-1, 0])
                continue
            style = dict(css)
            fields.extend([PALETTE[style.get("color", "black")], int(style.get("text-align") == "center")])
            probe = {k: v for k, v in item.items() if k.startswith(("text_char_", "text_family_")) or k == "text_em"}
            if probe.get("text_char_0") != ord(label) or "text_char_1" in probe:
                raise ValueError("unexpected tile label")
            data = request(dict(measure_text=True, **probe)).removeprefix("layout -1 -1 ")
            probes.append("panel glyph " + data + " metrics")
        panels.append("panel tiles " + request(box).removeprefix("layout ") + " " + " ".join(map(str, fields)))
    return panels + probes
