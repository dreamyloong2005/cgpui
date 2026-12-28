"""Bind widget commands to their own native rectangles before comparing the two documents."""


def _check(actual, rect, stroke=0, rgb=None):
    if (actual["border"] != stroke or (rgb is not None and int(actual["rgb"], 16) != rgb) or
            any(abs(a-b) > .0001 for a, b in zip(actual["bounds"], rect, strict=True))):
        raise ValueError("incorrect form paint placement or appearance")


def slider(frames, ink):
    (_, _), (_, thumb), (_, track) = frames
    rail, level, handle = ink["rectangles"]
    x, y, w, h = track
    _check(rail, track)
    _check(level, [x, y, w/2, h])
    _check(handle, thumb)


def verify(frames, panel, ink):
    items = panel["items"]
    rects = ink["rectangles"]
    if panel["widgets"] == ["checkbox"]:
        (_, _, marker), = frames
        draw, = rects
        if not items[1]["hidden"]:
            raise ValueError("expected a hidden indicator")
        _check(draw, marker, rgb=items[2]["fill"])
    elif panel["widgets"] == ["select"]:
        (_, choice), = frames
        if (len(rects) > 1) != (items[0].get("rule") == "dotted"):
            raise ValueError("unexpected select chrome")
        _check(rects[-1], choice, rgb=items[1]["fill"])
    elif ink.get("idle_carets"):
        top, index = 0, 0
        for i, (host, child) in enumerate(frames):
            x, y, w, h = host
            if h:
                _check(rects[index], [x, y+top, w, h], rgb=items[2*i]["fill"])
                x, y, cw, ch = child
                edge, rgb = items[2*i+1].get("border", (0, None))
                _check(rects[index+1], [x, y+top, cw, ch], edge, rgb)
                index += 2
            top += h
        if index != len(rects):
            raise ValueError("unexpected form column commands")
