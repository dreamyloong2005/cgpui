"""Retain the SVG geometry gate and compare both complete row and texture pixels."""
from hashlib import sha256
from math import isfinite

from . import protocol, row_ink_atlas, symbol_ink_control, symbol_ink_stream as ink


def _labels(subject, target, goal, labels):
    if subject["wrapper"]:
        if labels:
            raise ValueError("extra intrinsic SVG label")
        return None, None
    glyph, measured = labels
    count, draw = glyph.split(maxsplit=1)
    _, _, _, atlas = measured.split(maxsplit=3)
    if count != "1" or not draw.startswith("G "):
        raise ValueError("missing native SVG label")
    label = target["items"][-1]["label"]
    return draw, row_ink_atlas.word(atlas, label, *goal[-1][:2])


def _panel(subject, target, actual, goal, result):
    steps, initial, draws, texture, labels = result
    commands, images = ink.observe(subject, actual, draws)
    stroke, native = commands
    resource, = [i["resource"] for i in target["items"] if "resource" in i]
    if target["wrapper"]:
        w, h = goal[0][2:]
        frame, image = [0, 0, w+2, h+2], [1, 1, w, h]
        edge = [1, "solid", target["border"]]
    else:
        frame, image = goal[0], goal[3]
        edge = target["items"][0]["edge"]
    rgba = ink.texture(texture, native["bounds"])
    fixed = symbol_ink_control.pixels(resource, *image[2:])
    text, atlas = _labels(subject, target, goal, labels)
    view = [0, 0, *(max(a, b) for a, b in zip(frame[2:], stroke["bounds"][2:], strict=True))]
    actual_png, a = ink.render(view, stroke["bounds"], [stroke["width"], stroke["style"], stroke["rgb"]],
                               native["bounds"], rgba, text)
    control_png, b = ink.render(view, frame, edge, image, fixed, atlas)
    if a["glyph_runs"] != [i["label"] for i in subject["items"] if "label" in i]:
        raise ValueError("different SVG label")
    native.update(texture_sha256=sha256(rgba).hexdigest(), control_texture_sha256=sha256(fixed).hexdigest())
    return dict(actual_sha256=a["sha256"], control_sha256=b["sha256"], viewport=view,
                match=actual_png == control_png and rgba == fixed and a["glyph_runs"] == b["glyph_runs"],
                draws=commands, images=images, glyph_runs=a["glyph_runs"], control_glyph_runs=b["glyph_runs"],
                relayout_steps=steps, initial_size=initial)


def compare(case, results, compare_boxes):
    frames, diagrams = [], []
    prior = case.get("before", case["boxes"])
    for tree, first, (_, raw) in zip(case["boxes"][:-1], prior[:-1], results[:-1], strict=True):
        layout, draws, texture, *labels = raw.split("|")
        steps, width, height, bounds = layout.split(maxsplit=3)
        initial = [float(width), float(height)]
        if int(steps) != int("before" in case) or not all(isfinite(v) and v > 0 for v in initial):
            raise ValueError("missing initial SVG layout")
        icon = first if "ratio" in first else first["children"][0]["children"][0]
        if initial != [icon["height"] * icon["ratio"], icon["height"]]:
            raise ValueError("incorrect initial SVG layout")
        frames.append(protocol.rectangles(tree, bounds))
        diagrams.append((int(steps), initial, draws, texture, labels))
    frames.append(protocol.rectangles(case["boxes"][-1], results[-1][1]))
    result = compare_boxes(case, frames)
    rows = zip(case["surface"]["replaced"], case["replaced_controls"], result["actual"], result["control"],
               diagrams, strict=True)
    panels = [_panel(*row) for row in rows]
    if not panels or not all(p["match"] for p in panels):
        result.update(status="failed", reason="SVG texture or panel paint mismatch")
    return dict(result, replaced_ink=panels)
