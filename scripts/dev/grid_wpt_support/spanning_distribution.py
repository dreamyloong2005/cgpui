"""Independent arithmetic for reviewed §12.5.1 spanning configurations only.

Return (specified, pre-2023) track vectors. Neither vector may depend on
native results, case ids, WPT expected geometry or reference declarations.
"""


def fit(template, single, minimum, maximum, gap):
    """A spanning Ahem run and optionally one previously sized second track."""
    available = maximum - gap
    if template == "fit-content(40px) max-content" and single == 50:
        # Second track is affected but already at its limit. Grow the
        # non-affected first to the fit cap before going beyond limits.
        first = min(40, available - single)
        return (first, available - first), (0, available)
    if template == "min-content fit-content(40px)" and single in (0, 50):
        # Intrinsic maximums made the first track infinitely growable.
        # Grow the fit track to its limit, then give the remainder to the
        # non-affected first track instead of dropping that space.
        initial = max(0, minimum - gap - single) / 2
        second = max(single + initial, min(40, available - initial))
        return (available - second, second), (initial, second)
    if template == "min-content max-content fit-content(30px)" and single == 60:
        available -= gap
        share = (available - single) / 2
        if share <= 30:
            return (share, single, share), (0, available, 0)
    raise ValueError("outside the reviewed fit-content configurations")


def _run(item, css, words, vertical=False, **box):
    # Exclude paint-only colors, not any layout fields. The non-spanning
    # and spanning Ahem contributions follow from the actual word widths.
    item = {k: v for k, v in item.items() if not k.startswith(("fill_", "glyph_"))}
    expected = dict(declarations=css, vertical=vertical, vertical_rl=False, sideways=False,
                    space_width=10, line_height=10, min_content=max(words),
                    max_content=sum(words) + (len(words)-1)*10,
                    **{f"word_{i}": w for i, w in enumerate(words)}, **box)
    if item != expected:
        raise ValueError("unreviewed Ahem run or contribution")
    return item["min_content"], item["max_content"]


def panel(case, vertical):
    axis = "row" if vertical else "column"
    prop = f"grid-template-{axis}s"
    declarations = dict(s.split(":", 1) for s in case["declarations"].split(";"))
    template = declarations[prop]
    css = f"display:grid;{prop}:{template};{axis}-gap:5px;justify-content:start"
    css += ";align-content:start" if vertical else ""
    context = {k: v for k, v in case["context"].items()
               if not k.startswith("fill_") and k != "stack_level_zero" and
               not (k in ("shift_x", "shift_y") and v == 0)}
    expected = dict(padding_left=10, width=40, height=100) if vertical else dict(width=100, padding_top=10)
    if (case["property"] != "grid-panel" or context != expected or case["declarations"] != css
            or case["compare_baseline"] is not False):
        raise ValueError("unexpected panel context")
    *others, span = [child for child in case["children"] if not child.get("absolute")]
    padding = dict(padding_left=2) if vertical else dict(padding_top=2)
    spanning = ("grid-column-start:2;grid-row-start:1;grid-row-end:-1;writing-mode:vertical-lr"
                if vertical else "grid-column-start:1;grid-column-end:-1;grid-row-start:2")
    minimum, maximum = _run(span, spanning, [30, 20, 30], vertical, **padding)
    single = 0
    if others:
        [other] = others
        wide = template.endswith("fit-content(30px)")
        css = f"grid-{axis}-start:2"
        if vertical:
            css += ("" if wide else ";grid-row-end:3") + ";writing-mode:vertical-lr"
        _, single = _run(other, css, [30, 20] if wide else [50], vertical, **padding)
    specified, legacy = fit(template, single, minimum, maximum, 5)
    return prop, template, specified, legacy


def minmax(case):
    template = "minmax(min-content, 50px) minmax(max-content, 140px)"
    prop = "grid-template-columns"
    css = f"display:grid;{prop}:{template};grid-template-rows:50px 100px"
    if (case["context"] != {"width": 1000} or case["declarations"] != css or case["property"]
            or len(case["children"]) not in (3, 5)):
        raise ValueError("unexpected minmax grid")
    span, *others = case["children"]
    pct = dict(width_percent=100, height_percent=100)
    for i, item in enumerate(others):
        placement = f"grid-column-start:{1 + i%2};grid-row-start:{1 + i//2}"
        if item != dict(declarations=placement, **pct):
            raise ValueError("unexpected minmax content")
    spanning = "grid-column-start:1;grid-column-end:-1;grid-row-start:1"
    if len(others) == 4:
        spanning += ";grid-row-end:-1"
    minimum, maximum = _run(span, spanning, [50]*3, **pct)
    # After sharing min-content equally, the affected second track grows
    # up to 140. The first can absorb the excess before maximizing to 50.
    first = minimum / 2
    second = min(140, maximum - first)
    excess = maximum - first - second
    if not 0 < excess <= 50 - first:
        raise ValueError("unexpected distribution limits")
    return prop, template, (50, second), (50, second + excess)


def rectangles(tracks, count):
    """Exact border boxes in tree order for the one- and two-row probes."""
    left, right = tracks
    span = [0, 0, left + right, 50 if count == 3 else 150]
    boxes = [0, 0, 1000, 150, *span, 0, 0, left, 50, left, 0, right, 50]
    if count == 5:
        boxes.extend([0, 50, left, 100, left, 50, right, 100])
    return boxes


def paint(case, tracks, vertical):
    """Full independent paint expectation, including the panel advance.

    Layout in Ahem inline/block coordinates before transposing for rows.
    Columns use abspos markers with auto end (the containing block edge);
    the row markers have explicit end lines, so zero tracks paint nothing.
    """
    def rgb(item, prefix="fill_"):
        return [item[prefix + component] for component in "rgb"]

    *runs, span = [c for c in case["children"] if not c.get("absolute")]
    markers = case["children"][len(runs)+1:]
    if len(markers) != len(tracks):
        raise ValueError("missing track markers")
    extent = sum(tracks) + 5*(len(tracks)-1)
    top, commands = 10, []
    for item in [*runs, span]:
        left, width = (0, extent) if item is span else (tracks[0]+5, tracks[1])
        words = [item[f"word_{i}"] for i in range(3) if f"word_{i}" in item]
        ink, x, height = [], 0, 12
        for word in words:
            if x and x+word > width:
                x, height = 0, height+10
            ink.append([left+x, top+height-10, word, 10, *rgb(item, "glyph_")])
            x += word+10
        commands.append([left, top, width, height, *rgb(item)])
        commands.extend(ink)
        top += height
    left = 0
    for i, (marker, size) in enumerate(zip(markers, tracks, strict=True), 1):
        if vertical:
            css = f"grid-row-start:{i};grid-row-end:{i+1};writing-mode:vertical-lr"
            box = dict(width=5, bottom=0)
        else:
            css = f"grid-column-start:{i}"
            box = dict(height=5, right=0)
        if ({k: v for k, v in marker.items() if not k.startswith("fill_")}
                != dict(absolute=True, left=0, top=0, declarations=css, **box)):
            raise ValueError("unexpected track marker")
        width = size if vertical else 100-left
        if width > 0:
            commands.append([left, 0, width, 5, *rgb(marker)])
        left += size+5
    if vertical:
        commands = [[y, x, h, w, *color] for x, y, w, h, *color in commands]
    frame = [50, 100, extent] if vertical else [100, top, 20]
    commands.insert(0, [0, 0, *frame[:2], *rgb(case["context"])])
    return frame, commands
