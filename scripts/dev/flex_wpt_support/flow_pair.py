"""Two native layouts: compare retained WPT trees with independently laid-out controls."""
from copy import deepcopy
from ctypes import c_float

from grid_wpt_support import cascade

from . import flow_pair_boxes, flow_pair_source
from .reference_pixels import compare_ink
from .square_raster import draw

_PREFIX = "/css/css-flexbox/"
_NAMES = {"align-self-015", "auto-margins-003", "dynamic-bsize-change", "flexbox-dyn-resize-001",
          "dynamic-baseline-change", "dynamic-baseline-change-nested", "nested-orthogonal-flexbox-relayout",
          "percentage-widths-001", "align-items-baseline-overflow-non-visible",
          "multiline-last-baseline-item-count", "column-flex-child-center-with-indefinite-height",
          "flexbox-gap-position-absolute", "flexbox-with-multi-column-property", "percentage-heights-002",
          "anonymous-block", "align-baseline"}


def _case(path, row, browser):
    (ref, op), = row["references"]
    if op != "==" or not ref.startswith(_PREFIX) or any(v["metadata"] for v in row["variants"]):
        raise ValueError("unexpected variant or match relation")
    folder = path.parent
    control = (folder / ref[len(_PREFIX):]).resolve()
    if not control.is_relative_to(folder.resolve()) or control == path.resolve():
        raise ValueError("expected a distinct local reference")
    text, stages = flow_pair_source.document(path, folder, row["references"])
    title, targets = flow_pair_source.document(control, folder, [])
    if title != text:
        raise ValueError("changed caption")
    docs = [*stages, *targets]
    styles = cascade.computed_styles(docs, browser)
    if any(css[:doc["start"]] != styles[0][:docs[0]["start"]] or
           css[0].get("wrapper") != styles[0][0].get("wrapper") for doc, css in zip(docs, styles, strict=True)):
        raise ValueError("different containing blocks or captions")
    trees = [flow_pair_boxes.build(source, css) for source, css in zip(docs, styles, strict=True)]
    boxes, layers = trees[-2]
    controls, paint = trees[-1]
    if boxes == controls and layers == paint and len(stages) == 1:
        raise ValueError("static pair lost the tested distinction")
    case = dict(kind="flows", name=path.name, reference=ref, comparison="paired-native-boxes-and-ink",
                boxes=boxes+controls, layers=layers, expected=deepcopy(paint), surface=dict(paired=paint))
    if missing := targets[0].get("absent_stylesheet"):
        case["absent_control_stylesheet"] = missing
    if len(stages) == 2:
        initial = trees[0][0]
        if len(initial) != len(boxes) or initial == boxes:
            raise ValueError("missing retained resize")
        case["before"] = initial
    return case


def collect(path, row, browser):
    if path.stem not in _NAMES or row["urls"] != [_PREFIX + path.name]:
        return []
    try:
        return [_case(path, row, browser)]
    except (ValueError, OSError, KeyError, TypeError, IndexError) as error:
        return [dict(kind="unsupported", name=path.name, reason=f"paired control: {error}")]


def page(layers, results):
    ink, labels, y = [], [], 0
    for layer, frames in zip(layers, results, strict=True):
        # Logical layout positions are floats. Round the remaining space
        # to the same representation as a native layout origin.
        dx = c_float(max(0, layer.get("align_right", 0) - frames[0][2])).value
        ink.extend(draw(frames, layer["ink"], dx, y))
        for item, (x, top, width, height) in zip(layer["ink"], frames, strict=True):
            if "text" not in item:
                continue
            if min(width, height) <= 0:
                raise ValueError("empty text box")
            rect = [c_float(x+dx).value, top+y, width, height]
            if item.get("word"):
                # Keep the visible Ahem area, not unused space below it.
                rect = rect[:2] + list(item["word"])
            labels.append([item["text"], item["font"], rect])
        y += frames[0][3] + layer["gap"]
    return ink, labels


def compare(case, results):
    n = len(case["layers"])
    ink, labels = page(case["layers"], results[:n])
    target, expected = page(case["expected"], results[n:])
    # Paired controls can cover an entire 800px-tall body. Compare even
    # the offscreen portion; never silently crop it to the default viewport.
    verdict = compare_ink(dict(expected=target), ink, height=1024)
    verdict.update(observed_labels=labels, reference_labels=expected, reference_ink=target, bounds=results)
    if labels != expected:
        verdict.update(status="failed", reason="different native label placement")
    return verdict
