"""Compute non-Flex control strips including collapsed margins and scripted scroll offsets."""
from .flow_scroll_boxes import metrics, native
from .flow_scroll_script import expand
from .scroll_matrix_ink_source import describe
from .position_style import edges, px


def _reference(node, delta):
    css = node["style"]
    horizontal = css["writing-mode"] == "horizontal-tb"
    row = node["children"][0]["style"]["display"] == "inline-flex"
    along_x = horizontal == row
    rtl = css["direction"] == "rtl"
    backward = rtl if row else css["writing-mode"] == "vertical-rl"
    edge = px(css["border"].split()[0])
    main, cross = ("width", "height") if along_x else ("height", "width")
    axis = ["left", "right"] if along_x else ["top", "bottom"]
    if backward:
        axis.reverse()
    cross_axis = ["top", "bottom"] if along_x else ["left", "right"]
    line = total = previous = 0
    items = []
    for item in node["children"]:
        s = item["style"]
        border = 2 * px(s["border"].split()[0])
        margin = edges(s, "margin")
        start, end = [margin["margin_" + k] for k in axis]
        left, right = [margin["margin_" + k] for k in cross_axis]
        width = px(s[main]) + border
        height = px(s[cross]) + border
        if left != right or row != (s["display"] == "inline-flex"):
            raise ValueError("unsupported reference scroll margins")
        total += previous + start if row else max(previous, start)
        items.append((item["children"][0]["text"], total, left, width, height))
        total += width
        previous = end
        line = max(line, height + left + right)
    total += previous
    visible = min(total, px(css["max-" + main]))
    if line > px(css["max-" + cross]):
        raise ValueError("unexpected cross overflow")
    requested = delta.get("Left" if along_x else "Top", 0)
    distance = min(total - visible, max(0, -requested if backward else requested))
    w, h = (visible, line) if along_x else (line, visible)
    frames = {}
    for text, pos, pad, a, b in items:
        low = visible - pos - a + distance if backward else pos - distance
        rect = [edge+low, edge+pad, a, b] if along_x else [edge+pad, edge+low, b, a]
        frames[text] = rect
    return [0, 0, w + 2*edge, h + 2*edge], frames, (total, visible + 2*edge), along_x


def _appearance(test, control):
    skip = {"display", "flex-direction", "white-space"}
    if ({k: v for k, v in test["style"].items() if k not in skip} !=
            {k: v for k, v in control["style"].items() if k not in skip}
            or control["style"].get("white-space") != "nowrap"):
        raise ValueError("different scrollbar painting")
    labels = {item["children"][0]["text"]: item for item in control["children"]}
    for item in test["children"]:
        label, = item["children"]
        other = labels[label["text"]]
        if (other["children"][0]["style"] != label["style"] or item["style"]["flex"] != "none"
                or any(item["style"][key] != other["style"][key] for key in
                       ("width", "height", "border", "justify-content", "flex-direction"))):
            raise ValueError("different content in scrollbar matrix")


def collect(test, ref, name):
    boxes, expected, checks = [], [], []
    subjects, controls = [], []
    for panel, control, delta in expand(test, ref):
        _appearance(panel, control)
        box = native(panel)
        root, frames, length, x = _reference(control, delta)
        # The match script scrolls a normal-flow list, including reversed
        # DOM sequences. Keep its unscrolled slots for independent painting.
        _, initial, _, _ = _reference(control, {})
        source, target = describe(panel), describe(control)
        subjects.append(source)
        target.update(delta=delta, axis=int(not x), initial=initial, size=root, extent=length[0])
        controls.append(target)
        ordered = [frames[n["children"][0]["text"]] for n in panel["children"]]
        boxes.append(box)
        expected.append([root, *ordered])
        checks.append(metrics(box, 0, length if x else None, None if x else length))
    return [dict(kind="flows", comparison="scroll-matrix", boxes=boxes, expected=expected,
                 surface=dict(scroll_matrix=subjects), scroll_matrix_controls=controls), *checks]


def compare(case, results):
    ok = bool(results)
    for frames, expected in zip(results, case["expected"], strict=True):
        if frames[0:1] + frames[1::2] != expected:
            ok = False
        for leaf, label in zip(frames[1::2], frames[2::2], strict=True):
            for axis in (0, 1):
                center = lambda r: r[axis] + r[axis + 2] / 2
                if label[axis + 2] <= 0 or abs(center(leaf) - center(label)) > .01:
                    ok = False
    return dict(status="passed" if ok else "failed", actual=results)
