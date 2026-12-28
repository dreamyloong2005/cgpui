"""Independent clipped block and inline-block fieldset controls."""
from . import flows_ink, flows_ink_source, forms_ink_render, forms_ink_source, panel_surface, row_ink_atlas
from .row_ink_control import _paint


def overflow(case, raw, compare_boxes):
    subject, = case["surface"]["forms"]
    target, = case["forms_controls"]
    (trees, inks, _), = flows_ink_source.scenes(forms_ink_source.overflow(case))
    frames, tiles, _, _ = flows_ink._observe(trees, inks, raw)
    result = compare_boxes(case, [frames])
    # Inspect the untrimmed second command as well as its visible pixels.
    # Shortening the child at paint time is not a real scroll clip.
    fields = raw.split("|")[1].split()
    if len(fields) not in (18, 22) or fields[7] != "B" or fields[11] != "0":
        raise ValueError("invalid fieldset draw order")
    native = list(map(float, fields[12:16]))
    scissor = list(map(float, fields[18:]))
    if native != frames[2] or scissor != frames[1]:
        result.update(status="failed", reason="missing fieldset clip or wrong overflow extent")
    (outer, clip, child), = case["expected"]
    host, _, leaf = target["items"]
    edge, rgb = host["border"]
    reference = list(panel_surface.sides(outer, [edge]*4, rgb))
    x, y, w, h = clip
    if child[:2] != clip[:2]:
        raise ValueError("different overflow start")
    reference.append([x, y, min(w, child[2]), min(h, child[3]), leaf["fill"]])
    return (result, forms_ink_render.solid(subject, tiles, content=native, clip=scissor),
            forms_ink_render.solid(target, reference, content=child, clip=clip))


def _groove(rect, inset, title):
    # CSS fieldset UA groove, interrupted by the legend margin box.
    left, top, w, h = rect
    _, _, advance, height = title
    shift = max(0, height/2-1)
    box = [left, top+shift, w, h-shift]
    for i, colors in enumerate(((0x808080, 0xffffff), (0xffffff, 0x808080))):
        dark, light = colors
        x, y, w, h = box
        end = inset+advance+4
        for j, (*side, _) in enumerate(panel_surface.sides(box, [1]*4, 0)):
            if j:
                yield _paint("R", side, light if j in (1, 2) else dark)
            else:
                yield _paint("R", [x, y, inset-x, 1], dark)
                yield _paint("R", [end, y, x+w-end, 1], dark)
        box = [x+1, y+1, w-2, h-2]


def line(case, target, result, probes, masks):
    _, label, field = result["control"]
    em = case["expected"]["em"]
    title, = probes[1]
    left = field[0] + 2 + em * .75
    content = field[1] + max(2, title[3]) + em * .35
    origin = [label[:2], [left+2, field[1]], [left, content]]
    commands = list(_groove(field, left, title))
    for word, pos, (_, atlas) in zip(target["labels"], origin, masks, strict=True):
        commands.append(row_ink_atlas.word(atlas, word, *pos))
    return forms_ink_render.stream(target, " ".join([str(len(commands)), *commands]))
