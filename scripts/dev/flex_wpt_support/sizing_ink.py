"""Keep every original measurement assertion and require independently composed equal PNGs."""
from math import ceil

from . import protocol, self_ink_stream, sizing_ink_control, sizing_ink_stream


def _render(viewport, plane):
    data, trace = self_ink_stream.image(viewport, plane.commands)
    return data, dict(sha256=trace["sha256"], glyph_runs=plane.words, visible_glyphs=trace["glyph_runs"],
                      ahem=plane.ahem, rings=plane.rings, rectangles=[] if plane.rings else trace["rectangles"])


def _pair(source, control, frames, target, raw, probes):
    actual = sizing_ink_stream.actual(raw)
    reference = sizing_ink_control.paint(control, target, probes)
    # Include overflow of the final stretched item and all unclipped
    # lines of a narrow ratio item, even when the parent is one line tall.
    width = ceil(max(x+w for x, _, w, _ in frames+target))
    height = ceil(max(y+h for _, y, _, h in frames+target))
    extra = max((len(i.get("text", "").split())*int(i["style"]["line-height"][:-2])
                 for i in source+control if "line-height" in i["style"]), default=0)
    viewport = [0, 0, width, height+extra]
    data, a = _render(viewport, actual)
    expected, b = _render(viewport, reference)
    match = data == expected and a["glyph_runs"] == b["glyph_runs"]
    return dict(viewport=viewport, match=match, actual_sha256=a.pop("sha256"), **a,
                **{"control_"+key: value for key, value in b.items()})


def compare(case, results, compare_boxes):
    sources = case["surface"]["sizing"]
    n, count = len(sources), len(case["boxes"])
    draws, frames = [], []
    for i, (box, (_, response)) in enumerate(zip(case["boxes"], results[:count], strict=True)):
        if i < n:
            response, raw = response.split("|")
            draws.append(raw)
        frames.append(protocol.rectangles(box, response))
    result = compare_boxes(case, frames)
    targets = [result["control"]] if n == 1 else case["expected"]
    probes = iter(raw for _, raw in results[count:])
    pairs = zip(sources, case["sizing_controls"], frames[:n], targets, draws, strict=True)
    ink = [_pair(*pair, probes) for pair in pairs]
    if next(probes, None) is not None:
        raise ValueError("extra sizing probes")
    result["sizing_ink"] = ink
    if any(not record["match"] for record in ink):
        result.update(status="failed", reason="sizing panel paint mismatch")
    return result
