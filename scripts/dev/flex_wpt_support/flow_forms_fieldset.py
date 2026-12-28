"""Compare fieldset overflow and an inline-block legend baseline without Flex-derived targets."""
from .flow_forms_boxes import panel
from .geometry_text import _characters, text_fields
from .position_style import px
from .flow_scroll_boxes import metrics


def overflow(test, control):
    source, = test.roots
    field, = source["children"]
    ref, = control.roots
    clip, = ref["children"]
    leaf, = clip["children"]
    if (source["style"]["border"] != ref["style"]["border"] or source["style"]["border"] != "solid"
            or field["tag"] != "fieldset" or field["style"]["overflow-y"] != clip["style"]["overflow-y"]
            or field["style"]["border"] != "none" or field["style"]["padding"] != "0"
            or leaf["style"] != field["children"][0]["style"] or clip["style"]["max-height"] != "100%"
            or leaf["children"] or field.get("content")):
        raise ValueError("unmatched fieldset scroll controls")
    width, height, extent = px(ref["style"]["width"]), px(ref["style"]["height"]), px(leaf["style"]["height"])
    # A fieldset with neutral chrome and no legend exposes its anonymous
    # scrollable content. Both panels use the native overlay policy.
    b = panel(source, test.available)
    rects = [[0, 0, width+6, height+6], [3, 3, width, height], [3, 3, width, extent]]
    return [dict(kind="flows", comparison="form-overflow", boxes=[b], expected=[rects]),
            metrics(b, 1, heights=(extent, height))]


def _run(text):
    return text_fields(dict(text=text, default_family="Times New Roman"), {})


def baseline(test, control):
    source, = test.roots
    field, = source["children"]
    legend, = field["children"]
    ref, = control.roots
    other, = ref["children"]
    title, = other["children"]
    if (source["style"] != {"display": "flex", "align-items": "baseline"} or ref["style"] != {"display": "block"}
            or field["tag"] != "fieldset" or field["style"] or other["style"] != {"display": "inline-block"}
            or title["tag"] != legend["tag"] or legend["tag"] != "legend" or legend["style"] or title["style"]
            or source["content"] != ref["content"] or field["content"] != other["content"]
            or legend["text"] != title["text"] or title["children"] or legend["children"]):
        raise ValueError("unexpected fieldset line")
    group = dict(group_em=16, margin_left=2, margin_right=2)
    group.update(_characters("group_legend_", legend["text"]))
    group.update(_characters("group_content_", field["content"]))
    line = dict(style="display:flex;align-items:" + source["style"]["align-items"], available_width=test.available,
                children=[dict(_run(source["content"]), text_anonymous=True), group])
    probes = [dict(_run(label), measure_text=True, measure_baseline=True)
              for label in (ref["content"], title["text"], other["content"])]
    return [dict(kind="flows", comparison="form-fieldset-line", boxes=[line, *probes],
                 expected=dict(em=16, width=control.available))]


def compare(case, results):
    frames, ((_, base, w, h),), ((_, _, lw, lh),), ((_, content_base, cw, ch),) = results
    em = case["expected"]["em"]
    start = max(2, lh) + .35 * em
    height = start + ch + .625 * em + 2
    width = max(lw + 4, cw) + 1.5 * em + 4
    # The reference is a single line: align the inline block's last
    # content baseline with the leading label's alphabetic baseline.
    line = max(base, start + content_base)
    y = line - start - content_base
    label = [0, line - base, w, h]
    target = [[0, 0, case["expected"]["width"], max(y + height, line - base + h)], label, [w+2, y, width, height]]
    ok = all(abs(a-b) < .01 for actual, expected in zip(frames, target, strict=True)
             for a, b in zip(actual, expected, strict=True))
    return dict(status="passed" if ok else "failed", actual=frames, control=target)
