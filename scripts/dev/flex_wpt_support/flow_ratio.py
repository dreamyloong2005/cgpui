"""Compare shrink-to-fit and intrinsic widths to the fixed-width WPT control."""
from . import flow_ratio_source as source
from .position_style import px
from .sizing_ink_style import describe

NAME = "aspect-ratio-nonreplaced-max-content-contribution-001.html"


def _control(a, b, available):
    if (a["style"] != b["style"] or a["style"].keys() - {"display", "width", "overflow", "margin-bottom"} or
            a.get("text") or b.get("text") or len(a["children"]) != len(b["children"])):
        raise ValueError("different row")
    sample, *after = a["children"]
    target, *other = b["children"]
    wrapped = "aspect-ratio" not in sample["style"]
    if wrapped:
        if (target["style"] != sample["style"] or target["style"].keys() - {"background", "width", "float", "display"}
                or target["style"].get("width") not in (None, "max-content")
                or target["style"].get("display") not in (None, "inline-block", "inline-flex")
                or target["style"].get("float") not in (None, "left")):
            raise ValueError("different shrink-to-fit container")
        sample, = sample["children"]
        target, = target["children"]
    css = dict(target["style"])
    width, height = px(css.pop("width")), px(css["height"])
    subject = dict(sample["style"])
    subject.pop("aspect-ratio")
    sizing = subject.pop("width", None)
    if (sizing not in (None, "fit-content", "max-content") or subject != css or
            css.keys() - {"height", "background", "font", "padding", "border", "display", "overflow"} or
            len(sample["children"]) != len(target["children"])):
        raise ValueError("nonmatching fixed-width control")
    nested = bool(sample["children"])
    if nested:
        if css != dict(css, display="flex"):
            raise ValueError("unknown label parent")
        sample, = sample["children"]
        target, = target["children"]
        if sample["style"] or target["style"] or target["children"]:
            raise ValueError("unexpected nested text style")
    if target.get("text") != sample.get("text"):
        raise ValueError("changed ratio label")
    size, kind = css.get("border", "0 solid").split()
    if kind != "solid":
        raise ValueError("unsupported reference border")
    inset = px(size) + px(css.get("padding", "0"))
    w, h = width + 2*inset, height + 2*inset
    outer = px(b["style"]["width"]) if "width" in b["style"] else available
    frames = [[0, 0, outer, h], [0, 0, w, h]]
    if wrapped:
        frames.append([0, 0, w, h])
    if nested:
        frames.append([inset, inset, width, height])
    if after:
        label, = after
        reference, = other
        if label != reference or label["style"] or b["style"]["display"] != "flex":
            raise ValueError("different adjacent label")
    return frames, after


def collect(path, row):
    if path.name != NAME or path.parent.name != "css-flexbox" or row["type"] != "reftest":
        return []
    try:
        test, control, ref = source.read(path, row)
        cases = []
        for i, (a, b) in enumerate(zip(test.roots, control.roots, strict=True)):
            expected, labels = _control(a, b, control.available)
            probes = [dict(source.label(label, test.font), measure_text=True) for label in labels]
            cases.append(dict(kind="flows", name=f"{path.name} #{i+1}", reference=ref, comparison="ratio-block",
                              boxes=[source.native(a, test), *probes], expected=expected,
                              surface=dict(sizing=describe([a], font=test.font)),
                              sizing_controls=describe([b], font=control.font)))
        return cases
    except (ValueError, TypeError, KeyError, IndexError, OSError) as error:
        return [dict(kind="unsupported", name=path.name, reason=f"ratio: {error}")]


def compare(case, results):
    frames, *probes = results
    expected = list(case["expected"])
    if probes:
        ((label,),) = probes
        if min(label[2:]) <= 0:
            raise ValueError("empty label")
        expected.append([expected[1][2], 0, label[2], expected[0][3]])
    return dict(status="passed" if frames == expected else "failed", actual=frames, control=expected)
