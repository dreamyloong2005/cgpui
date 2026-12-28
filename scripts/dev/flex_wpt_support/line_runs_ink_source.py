"""Send the authored tree and unpositioned, isolated font/form probes only."""
from copy import deepcopy

from .figure_ink_source import nodes


def _live(tree, panel, request):
    clone = deepcopy(tree)
    for box, item in zip(nodes(clone), panel["items"], strict=True):
        if item["fill"] is not None:
            box["image_background"] = item["fill"]
        if "border" in item:
            box["border_ink"] = item["border"]
        if item["text"] or box is clone:
            box["run_ink"] = item["ink"]
    return "panel line_runs -1 " + request(clone).removeprefix("layout ")


def _atlas(box, request, strut):
    original = request(box).removeprefix("layout ")
    raw = "".join(chr(box[f"text_char_{i}"]) for i in range(sum(k.startswith("text_char_") for k in box)))
    labels = [raw]
    if strut:
        labels = []
    elif any(k.startswith("text_break_") for k in box):
        labels = raw.split(" ")
        if not all(box.get(f"text_break_{i}") for i in range(1, len(labels))):
            raise ValueError("unsupported mixed forced break")
    runs = []
    for label in labels:
        fields = {k: v for k, v in box.items() if k == "text_em" or k.startswith("text_family_")}
        fields.update({f"text_char_{i}": ord(c) for i, c in enumerate(label)})
        probe = request(dict(fields, measure_text=True)).removeprefix("layout -1 -1 ")
        runs.append(probe + " phrase")
    return f"panel line_runs {len(runs)} " + "|".join([original, *runs])


def requests(case, request):
    panels, trees = case["surface"]["line_runs"], case["boxes"]
    if case["comparison"] == "indefinite-height-label":
        from .self_ink_source import _word
        live, measure = trees
        source, = panels
        return ["panel scroll_text 0 " + request(live).removeprefix("layout "), request(measure),
                *(_word(measure, w, request) for w in source["text"].split())]
    count = len(panels)
    lines = [_live(tree, panel, request) for tree, panel in zip(trees[:count], panels, strict=True)]
    for index, box in enumerate(trees[count:]):
        if box.get("radio_em") or box.get("text_input"):
            isolated = dict(box, image_background=0xf8f8f8, run_ink=0) if box.get("text_input") else box
            lines.append("panel line_runs -1 " + request(isolated).removeprefix("layout "))
        else:
            lines.append(_atlas(box, request, index in case.get("line_runs_struts", [])))
    return lines
