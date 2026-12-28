"""Empty native controls in Grid: compare panel advances and complete skin bounds."""
from hashlib import sha256
import math

from . import boxes, cascade, diagram, protocol, viewport
from .parsing_cases import case
from .reftest_header import DiagramFixture, stylesheet

PREFIX = "stretch-grid-item-"
SOURCES = {
    "button-overflow": "82491c46a522fab4dbdec4b7d3576477a04077b33df00051b705b9a296e46c04",
    "button-overflow-ref": "317217c333fa0c411eaf2d4ad99cad5f4fce4ce9daadaa2fc8c90a36848d1935",
    "checkbox-input": "71a7243008b6ec83d5f053bab79a8ee0d860dbbc3a752c4fd0220ce81bdeadcf",
    "checkbox-input-ref": "361a2864d3ecbbf87a881613064b096bc66b916788e8569b8929766b01b47a5c",
    "radio-input": "2f5009fe1bb973d60c143c26712b95761cbfddc80ae2569da658f838acf9ac5d",
    "radio-input-ref": "d5687de368558f48917b8e2ef9b33f89450ce2fc856805051718db7505e9fe88",
    "text-input-overflow": "9c45ea11e843479683e5406704f9ef97c36b3f187ca8f8cb250cfc28d0a5f177",
    "text-input-overflow-ref": "f9e31deda6034835fa0e73ae2da8158986870e5c8a81eb8e46f4ff2f264cb0bb",
}


class Controls(DiagramFixture):
    tags = {"div", "br", "button", "input"}

    def handle_starttag(self, tag, attrs):
        super().handle_starttag(tag, attrs)
        if tag == "input" and (kind := dict(attrs).get("type")):
            if kind not in ("checkbox", "radio"):
                raise ValueError("unexpected toggle type")
            self.nodes[-1]["attrs"]["type"] = kind


def _source(grid, name):
    path = grid / name
    key = name.removeprefix(PREFIX).removesuffix(".html")
    if sha256(path.read_bytes()).hexdigest() != SOURCES.get(key):
        raise ValueError("unreviewed control or skin rules")
    doc = Controls(path, grid)
    if doc.executable or doc.stack or doc.special or doc.loose_text:
        raise ValueError("unexpected control tree")
    return dict(selector="*", css=stylesheet(doc.css), nodes=doc.nodes, check_wrapper=True)


def _panel(node, style, root=None):
    kind = node["attrs"].get("type", "text_field") if node["tag"] == "input" else "button"
    if (node["text"] or node.get("offsets") or style.get("font-family") != "Arial" or
            style.get("overflow-x") != style.get("overflow-y")):
        raise ValueError("expected a single empty native control")
    overflow = style.get("overflow-x", "visible")
    if kind == "text_field" and overflow != "clip":
        raise ValueError("text input retains its UA clip")
    # No content can overflow an empty button; the scroll case appears
    # on both sides. Pass the computed scrollability for the §6.6 minimum.
    item = boxes.dimensions({k: v for k, v in style.items() if k not in {"overflow-x", "overflow-y"}})
    if overflow != "visible":
        scroll = overflow in ("auto", "scroll", "hidden")
        item.update(scrollable_x=scroll, scrollable_y=scroll, hidden=overflow == "hidden")
    item.update(text_em=boxes.px(style["font-size"]), **{kind: True})
    diagram.stroke(item, style, False)
    ctx = {}
    if root:
        ctx = boxes.root_box(root, {})
        diagram.stroke(ctx, root, True)
        ctx["inline_panel"] = root["display"] == "inline-grid"
    return case(node["line"], "reftest", boxes.template(root or {}), "alignment-control",
                context=ctx, children=[item])


def _skin(style, toggle):
    fields = ({"width", "height"} if toggle else
              {"min-width", "min-height", "align-self", "justify-self", "box-sizing", "overflow-x", "overflow-y"})
    chrome = {k: v for k, v in style.items() if k not in fields}
    if style.get("overflow-x") == "scroll":
        chrome["scrollbars"] = True
    return chrome


def requests(grid, name, ref, browser):
    if ref != name.replace(".html", "-ref.html"):
        raise ValueError("unexpected control reference")
    a, b = [_source(grid, n) for n in (name, ref)]
    tests, controls = cascade.computed_styles([a, b], browser)
    toggle = name.endswith(("-checkbox-input.html", "-radio-input.html"))
    if (tests[0]["wrapper"] != controls[0]["wrapper"] or
            any(viewport.origin(css, diagram=True) == toggle for css in (tests, controls))):
        raise ValueError("different control panel line contexts")
    nodes, refs = a["nodes"], b["nodes"]
    if toggle:
        if ([n["parent"] for n in nodes] != [-1, 0] or len(refs) != 1 or
                tests[0].get("display") != "grid" or nodes[1]["attrs"]["type"] != refs[0]["attrs"]["type"] or
                {"width", "height"} & tests[1].keys() or not {"width", "height"} <= controls[0].keys() or
                _skin(tests[1], True) != _skin(controls[0], True)):
            raise ValueError("unexpected toggle or standalone control")
        row = _panel(nodes[1], tests[1], tests[0])
        return [row | dict(reference=ref, reference_case=_panel(refs[0], controls[0]), compare_baseline=False)]
    rows = []
    for i, (n, r, s, t) in enumerate(zip(nodes, refs, tests, controls, strict=True)):
        if any(n.get(k) != r.get(k) for k in ("tag", "parent", "text", "offsets", "space_before")):
            raise ValueError("different control tree or line breaks")
        if n["tag"] not in ("input", "button"):
            if s != t:
                raise ValueError("different panel tracks or inherited line rules")
            continue
        if (n["parent"] != i-1 or tests[i-1].get("display") != "inline-grid" or
                {"min-width", "min-height"} & s.keys() or t.get("min-width") != t.get("min-height") or
                t.get("min-width") != "0px" or _skin(s, False) != _skin(t, False)):
            raise ValueError("different button skin or unsupported minimum")
        row, target = _panel(n, s, tests[i-1]), _panel(r, t, controls[i-1])
        if protocol.request(0, row) == protocol.request(0, target):
            raise ValueError("indistinguishable control sizing queries")
        rows.append(row | dict(reference=ref, reference_case=target, panel_index=len(rows), compare_baseline=True))
    if len(rows) != 20:
        raise ValueError("missing overflow control panels")
    return rows


def compare(row, data, references):
    if len(references) != 1 or references[0][0] != "ok":
        return dict(status="failed", error="missing control reference")
    try:
        frame = list(map(float, data.split()))
        target = list(map(float, references[0][1].split()))
        if (len(frame) != 6 + row["compare_baseline"] or not all(map(math.isfinite, frame)) or
                min(frame[:2]+frame[-2:]) <= 0 or min(frame[-4:-2]) < 0 or
                frame[-4]+frame[-2] > 800 or frame[-3]+frame[-1] > 600 or frame != target):
            return dict(status="failed", error="different or invalid control bounds", frame=frame, expected_frame=target)
    except ValueError:
        return dict(status="failed", error="invalid native control data")
    return dict(status="passed", comparison="identical native control frames", frame=frame, expected_frame=target)
