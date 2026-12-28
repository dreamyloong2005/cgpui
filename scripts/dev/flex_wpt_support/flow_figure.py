"""Vertical and replaced Flexbox figures, with local, independently parsed controls."""
from xml.etree.ElementTree import ParseError

from . import flow_figure_images, flow_figure_source, flow_figure_surfaces, flow_figure_vertical
from .reference_pixels import compare_ink

_NAMES = {"css-flexbox-row", "css-flexbox-row-reverse", "css-flexbox-test1", "css-flexbox-img-expand-evenly",
          "aspect-ratio-intrinsic-size-007", "flexbox-definite-cross-size-constrained-percentage"}


def collect(path, row):
    if path.stem not in _NAMES or path.parent.name != "css-flexbox" or row["type"] != "reftest":
        return []
    try:
        test, control, ref = flow_figure_source.documents(path, row)
        if path.stem.startswith("css-flexbox-row"):
            data = flow_figure_vertical.rows(test, control)
            method = "figure-vertical-atomic-rgb"
        elif path.stem == "css-flexbox-test1":
            data = flow_figure_vertical.digits(test, control)
            method = "figure-fullwidth-label-boxes"
        else:
            data = flow_figure_images.build(test, control)
            method = "figure-replaced-border-boxes"
        data.update(flow_figure_surfaces.build(test, control))
        return [dict(kind="flows", name=path.name, reference=ref, comparison=method, **data)]
    except (ValueError, TypeError, KeyError, IndexError, OSError, ParseError) as exc:
        return [dict(kind="unsupported", name=path.name, reason=f"figure: {exc}")]


def compare(case, results):
    frames, = results
    if "colors" not in case:
        ok = frames[case.get("first", 0):] == case["expected"]
        return dict(status="passed" if ok else "failed", actual=frames)
    ink = [case["backdrop"]] if "backdrop" in case else []
    surfaces = [r + [color] for r, color in zip(frames, case["colors"], strict=True) if color is not None]
    verdict = compare_ink(case, ink + surfaces)
    if "outer" in case and frames[0] != case["outer"]:
        verdict.update(status="failed", reason="different panel border box")
    if "labels" in case:
        observed = [label + [frame] for label, frame in zip(case["labels"], surfaces, strict=True)]
        verdict["observed_labels"] = observed
        if observed != case["reference_labels"]:
            verdict.update(status="failed", reason="different fullwidth label positions")
    return verdict
