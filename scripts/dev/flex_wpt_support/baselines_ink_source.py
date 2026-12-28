"""Transport only the authored inline tree, its paint flags and isolated font masks."""


def requests(case, request):
    panels = case["surface"]["baselines"]
    lines, probes = [], []
    for box, panel in zip(case["boxes"][:len(panels)], panels, strict=True):
        host = box["children"][1]
        fields = [panel["fill"], panel["edge"]]
        for item, visible in zip(host["children"], panel["visible"], strict=True):
            fields.append(int(visible))
            if visible and "text_em" in item:
                probe = {k: v for k, v in item.items() if k.startswith(("text_family_", "text_char_"))
                         or k in ("text_em", "monospace", "courier", "sans_serif")}
                raw = request(dict(probe, measure_text=True)).removeprefix("layout -1 -1 ")
                probes.append("panel glyph " + raw + " metrics")
        tree = request(box).removeprefix("layout ")
        lines.append("panel baselines " + tree + " " + " ".join(map(str, fields)))
    measures = case["boxes"][len(panels):]
    if any(not (b.get("measure_text") and b.get("measure_baseline")) for b in measures):
        raise ValueError("invalid standalone baseline measurement")
    return lines + list(map(request, measures)) + probes
