"""Native form control reftests, independent control documents and observable geometry."""
from copy import deepcopy

from . import flow_forms_fieldset, flow_forms_paint, flow_forms_source
from .flow_forms_boxes import panel, skin
from .position_style import px

_NAMES = {"checkbox-aspect-ratio-calc-height-in-flex", "fieldset-as-item-overflow", "fieldset-baseline-alignment",
          "flexitem-stretch-range", "select-element-multiple", "select-element-zero-height-001",
          "select-element-zero-height-002", "stretch-flex-item-checkbox-input", "stretch-flex-item-radio-input",
          "stretch-input-in-column"}


def _toggles(test, control):
    boxes, expected = [], []
    for source, target in zip(test.roots, control.roots, strict=True):
        item, = source["children"]
        css = target["style"]
        if (skin(item) != skin(target) or css["display"] != "block" or
                css.keys() != {"display", "width", "height", "margin"} or css["margin"] != "0"):
            raise ValueError("different toggle types or presentation")
        boxes.append(panel(source, test.available))
        rect = [0, 0, px(css["width"]), px(css["height"])]
        expected.append([rect, rect])
    return [dict(kind="flows", comparison="form-toggles", boxes=boxes, expected=expected)]


def _paired(test, control, name):
    boxes, controls, styles = [], [], []
    for source, other in zip(test.roots, control.roots, strict=True):
        if skin(source) != skin(other):
            raise ValueError("different form appearance or contents")
        boxes.append(panel(source, test.available))
        controls.append(panel(other, control.available))
        styles.append(skin(source))
    if boxes == controls:
        raise ValueError("form projection lost the tested distinction")
    if name == "flexitem-stretch-range":
        test_box, = boxes
        ref_box, = controls
        for part in (1, 2):
            a, b = deepcopy(test_box), deepcopy(ref_box)
            a["children"][0]["range_part"] = b["children"][0]["range_part"] = part
            boxes.append(a)
            controls.append(b)
        kind = "form-range"
    else:
        kind = "form-native-pair"
    return [dict(kind="flows", comparison=kind, boxes=boxes + controls, expected=styles)]


def collect(path, row):
    if path.stem not in _NAMES or row["type"] != "reftest" or path.parent.name != "css-flexbox":
        return []
    try:
        test, control, ref = flow_forms_source.documents(path, row)
        if path.stem == "fieldset-as-item-overflow":
            cases = flow_forms_fieldset.overflow(test, control)
        elif path.stem == "fieldset-baseline-alignment":
            cases = flow_forms_fieldset.baseline(test, control)
        elif path.stem.startswith("stretch-flex-item-"):
            cases = _toggles(test, control)
        else:
            cases = _paired(test, control, path.stem)
        flow_forms_paint.describe(cases[0], test, control)
        for i, case in enumerate(cases):
            case.update(name=f"{path.name} #{i+1}", reference=ref)
        return cases
    except (ValueError, TypeError, KeyError, IndexError, OSError) as exc:
        return [dict(kind="unsupported", name=path.name, reason=f"form: {exc}")]


def compare(case, results):
    kind = case["comparison"]
    if kind == "form-fieldset-line":
        return flow_forms_fieldset.compare(case, results)
    if kind in ("form-overflow", "form-toggles"):
        ok = bool(results) and results == case["expected"]
    else:
        n = len(results) // 2
        ok = bool(n) and results[:n] == results[n:]
        if kind == "form-range":
            (_, box), (_, thumb), (_, track) = results[:n]
            ok &= all(min(rect[2:]) > 0 and abs(rect[1]+rect[3]/2 - (box[1]+box[3]/2)) < .001
                      for rect in (thumb, track))
        elif kind == "form-native-pair":
            for frames, box in zip(results[:n], case["boxes"][:n], strict=True):
                root, *items = frames
                for child, (x, y, w, h) in zip(box["children"], items, strict=True):
                    ok &= 0 <= x < x+w <= root[2]
                    if "choice_em" in child or "checkbox_em" in child:
                        ok &= h > 0
        else:
            raise ValueError("unknown form comparison")
    return dict(status="passed" if ok else "failed", actual=results)
