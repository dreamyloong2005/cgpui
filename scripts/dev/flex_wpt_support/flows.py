"""Local-reference flex-* reftests with independent control layouts."""
from math import isfinite
from . import flow_documents, flow_float, flow_float_control, flow_ratio, flow_margins, flow_multiline

from . import flows_baselines, flows_basis, flows_controls, flows_fixed, flows_matrix, flows_rgb, flows_svg
from . import flows_scope as scope, flows_inline, flow_table, flow_editable, flow_pair, flow_forms, flow_figure
from .flows_changes import phases
from .flows_labels import panels
from .flows_source import Panel, cascade
from .flows_svg_source import Symbols
from .reference_labels import defaults

_PREFIX = "/css/css-flexbox/"
_COMPARERS = {"labelled-flow-border-boxes": flows_controls, "caption-relative-solid-rgb": flows_rgb,
              "float-context": flow_float_control, "float-viewport": flow_float_control,
              "ratio-block": flow_ratio, "auto-margin-panels": flow_margins,
              "multiline-float-rgb": flow_multiline, "multiline-table-labels": flow_multiline,
              "nested-label-baselines": flows_baselines, "intrinsic-cell-border-boxes": flows_matrix,
              "stretched-column-basis": flows_basis, "replaced-icon-viewports": flows_svg,
              "inline-native-runs": flows_inline, "table-control-rgb": flow_table,
              "paired-native-boxes-and-ink": flow_pair, "document-item": flow_documents}


def _case(path, name, row, browser):
    url, = row["urls"]
    (ref, relation), = row["references"]
    if (relation != "==" or any(v["metadata"] for v in row["variants"])
            or ref not in {_PREFIX + name[:-5] + "-ref.html", _PREFIX + "reference/" + path.name,
                           _PREFIX + "reference/" + path.stem + "-ref.html"}):
        raise ValueError("unexpected reference, relation or metadata")
    source = Symbols if scope.SVG.fullmatch(name) else flows_inline.Inline if scope.INLINE.fullmatch(name) else Panel
    test = source(path, url)
    target = source(test.base / ref.lstrip("/"), ref)
    states = [] if source is Symbols else phases(test)
    labelled = scope.LABELLED.fullmatch(name)
    if (target.scripts or target.refs or test.refs != row["references"] or test.caption != target.caption
            or labelled and test.ahem != target.ahem or "".join(test.headings) != "".join(target.headings)):
        raise ValueError("different headings, caption, scripts or references")
    if scope.MATRIX.fullmatch(name) and len(states) == 1:
        return dict(kind="flows", name=name, reference=ref, **flows_matrix.build(test, target))
    if source is Symbols:
        return dict(kind="flows", name=name, reference=ref, **flows_svg.build(test, target))
    needs_font = labelled or scope.BASELINE.fullmatch(name) or scope.BASIS.fullmatch(name) or scope.INLINE.fullmatch(name)
    face, em = defaults(browser) if needs_font else (None, 16)
    cascade(target, em)
    for state in states:
        cascade(state, em)
        if state.available != target.available:
            raise ValueError("different containing blocks")
    if source is flows_inline.Inline:
        data = flows_inline.build(test, target, face, em)
        before = []
    elif scope.BASIS.fullmatch(name) and len(states) == 1:
        data = flows_basis.build(test, target, face, em)
        before = []
    elif scope.BASELINE.fullmatch(name) and len(states) == 1:
        data = flows_baselines.build(test, target, face, em)
        before = []
    elif labelled:
        data = panels(states[-1], target, face, em, multiline=name.startswith("flex-lines/"))
        before = [panels(state, target, face, em, initial=True)["boxes"] for state in states[:-1]]
    else:
        data = flows_rgb.build(states[-1])
        data["expected"] = flows_fixed.expected(target)
        before = [flows_rgb.build(state)["boxes"] for state in states[:-1]]
    if before:
        data.update(before=before[0], during=before[1:])
    return dict(kind="flows", name=name, reference=ref, **data)


def collect(path, row, browser=None):
    if row["type"] != "reftest" or len(row["urls"]) != 1:
        return []
    name = row["urls"][0].removeprefix(_PREFIX)
    if rows := flow_ratio.collect(path, row) or flow_forms.collect(path, row) or flow_figure.collect(path, row):
        return rows
    if browser and (rows := flow_margins.collect(path, row, browser) or flow_multiline.collect(path, row, browser)
                    or flow_table.collect(path, row, browser) or flow_pair.collect(path, row, browser)
                    or flow_documents.collect(path, row, browser) or flow_float.collect(path, row, browser)):
        return rows
    if (not scope.handles(name) or not path.as_posix().endswith("/" + name)
            or row["urls"][0] != _PREFIX + name):
        return []
    try:
        if name == scope.EDITABLE:
            return [flow_editable.collect(path, row)]
        return [_case(path, name, row, browser)]
    except (ValueError, TypeError, IndexError, OSError, KeyError, StopIteration) as exc:
        return [dict(kind="unsupported", name=name, reason=f"flow control: {exc}")]


def compare(case, results):
    try:
        if len(results) != len(case["boxes"]):
            raise ValueError("missing native results")
        for box, frames in zip(case["boxes"], results, strict=True):
            if not frames or not box.get("measure_baseline") and frames[0][:2] != [0, 0] or any(
                    len(r) != 4 or not all(map(isfinite, r)) or min(r[2:]) < 0 for r in frames):
                raise ValueError("invalid native flow rectangle")
        comparison = case["comparison"]
        if comparison in _COMPARERS:
            return _COMPARERS[comparison].compare(case, results)
        if comparison.startswith("form-"):
            return flow_forms.compare(case, results)
        if comparison.startswith("figure-"):
            return flow_figure.compare(case, results)
        raise ValueError("unknown comparison")
    except (ValueError, IndexError, KeyError, TypeError, OverflowError) as exc:
        return dict(status="failed", actual=results, reason=str(exc))
