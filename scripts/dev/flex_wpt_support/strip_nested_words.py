"""Independent native glyph masks for the nested normal-font inline controls."""
from . import row_ink_control, visual_pixels
from .panel_colors import color


def _stream(control, probes):
    commands = []
    for rect, (fill, edges) in control["layers"]:
        if fill is not None:
            commands.append(row_ink_control._paint("R", rect, color(fill)))
        if edges:
            if len(edges) != 4 or any(v != [1, "solid", "black"] for v in edges.values()):
                raise ValueError("unexpected inline group border")
            commands.append(row_ink_control._paint("B 1", rect, 0))
    for word, x, y in control["labels"]:
        if not float(x).is_integer() or not float(y).is_integer():
            raise ValueError("fractional text position needs atlas phases")
        commands.append(row_ink_control._word(probes[word], word, x, y))
    return " ".join([str(len(commands)), *commands])


def compare(case, result, streams, measurements):
    probes = iter(value for _, value in measurements)
    rows = []
    for surface, ctrl, stream in zip(case["surface"]["nested"], case["row_controls"], streams, strict=True):
        words = [n["word"] for n in surface if "word" in n]
        masks = {word: next(probes, "") for word in words}
        if len(masks) != len(words) or not all(masks.values()):
            raise ValueError("ambiguous inline probes")
        # Contain all overflowing labels, e.g. the text below a zero-height box.
        view = [0, 0, 800, 600]
        actual, a = visual_pixels.render(view, stream)
        target, b = visual_pixels.render(view, _stream(ctrl, masks))
        if a["glyph_runs"] != words or b["glyph_runs"] != [word for word, _, _ in ctrl["labels"]]:
            raise ValueError("missing nested text")
        rows.append(dict(actual_sha256=a["sha256"], control_sha256=b["sha256"], viewport=view,
                         glyph_runs=words, match=actual == target))
        if actual != target:
            result.update(status="failed", reason="incorrect nested inline paint")
    if not rows or next(probes, None) is not None:
        raise ValueError("unmatched inline masks")
    return dict(result, row_ink=rows)
