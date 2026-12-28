"""Right-aligned inline advances and solid text coverage from independent probes."""


def check(plan, frames, probes):
    w, h = plan["width"], plan["height"]
    outer = [0, 0, w, h]
    if plan["side"] == "solid":
        for x, y, width, height in frames[1:]:
            (_, _, advance, line), = next(probes)
            if (min(advance, line) <= 0 or min(x, y) < 0 or width < advance or height < line
                    or x + advance > w or y + line > h):
                raise ValueError("text would show outside the solid background")
        return [outer], frames[:1]
    (_, _, space, _), = next(probes)
    items = plan["items"]
    x = w - sum(a for a, _ in items) - space * (len(items)-1)
    if x < 0 or space <= 0 or len({height for _, height in items}) != 1:
        raise ValueError("unexpected inline wrapping or baseline")
    control = [outer]
    for width, height in items:
        control.append([x, 0, width, height])
        x += width + space
    return control, [frames[0], *frames[1::2]]
