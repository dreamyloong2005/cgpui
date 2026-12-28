"""Require retained native content in addition to matching document pixels."""
from math import isfinite


def _images(report, raw, bounds):
    tokens = iter(raw.split())
    images = []
    for fill, frame in zip(report["rectangles"], bounds[1:], strict=True):
        asset = int(next(tokens, ""))
        size = [float(next(tokens, "")) for _ in range(2)]
        rects = [[float(next(tokens, "")) for _ in range(4)] for _ in range(3)]
        if (asset != 1 or size != [300, 150] or min(frame[2:]) <= 0 or
                not all(r == frame for r in [fill["bounds"], *rects])):
            raise ValueError("missing native iframe or changed empty-document clip")
        images.append(dict(id=asset, size=size, clip=rects[2], bounds=rects[1], source="about:blank"))
    if len(images) != 2 or next(tokens, None) is not None:
        raise ValueError("unexpected iframe count")
    report.update(images=images)


def _editor(report, raw, frames):
    baseline, x, y, prefix, cx, cy, value = map(float, raw.split())
    if (not all(map(isfinite, (baseline, x, y, prefix, cx, cy, value))) or
            abs(baseline-prefix) > 1/64 or [x, y] != frames[1][:2]):
        raise ValueError("missing inline text baseline")
    # The control's exported centered baseline positions its inline sibling.
    # Preserve the actual native value origin and caret, without recentring.
    report.update(editor=dict(exported_baseline=baseline, prefix_origin=[x, y], prefix_baseline=prefix,
                              value_origin=[cx, cy], value_baseline=value, value_delta=value-baseline,
                              caret=report["rectangles"][-1]["bounds"]))


def check(case, index, report, extra, frames):
    surface = case["surface"]
    mode = surface["document_item"]
    words, colors = [], []
    rects = report["rectangles"]
    if mode == "iframe":
        if index:
            colors = [r[-1] for r in case["expected"]]
        else:
            colors = case["colors"]
            raw, = extra
            _images(report, raw, frames)
    elif mode == "columns":
        colors = [*(case["control_colors"] if index else case["colors"]), 0x00ff00]
        text, family, em = case["text"]
        if family == "ahem":
            for rect, word in zip(rects[3:], text.split(), strict=True):
                if rect["bounds"][2:] != [len(word)*em, em]:
                    raise ValueError("invalid Ahem column coverage")
                colors.append(0)
        else:
            words = text.split()
    elif mode == "button":
        colors = surface["brushes"][index]
    elif mode == "editor":
        colors = [*surface["brushes"][index], 0]
        raw, = extra
        if len(rects) != 3:
            raise ValueError("missing native input decoration")
        _editor(report, raw, frames)
        words = [case["prefix"], case["value"]]
    elif mode in ("root", "quirks"):
        words = [case["text"]]
        if mode == "quirks":
            colors = [r[-1] for r in case["expected"]] if index else case["colors"]
    if colors != [int(r["rgb"], 16) for r in rects] or report["glyph_runs"] != words:
        raise ValueError("missing document glyphs or brushes")
    if [r["border"] for r in rects if r["border"]] != ([2] if mode in ("editor", "button") else []):
        raise ValueError("unexpected form control edges")
