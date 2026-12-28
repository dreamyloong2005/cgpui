"""Percentage block and stretched images with independent subdirectory controls."""
from .flows_source import Panel
from .geometry_text import text_fields
from .position_style import px
from .reference_alignment_source import geometry
from .reference_labels import defaults
from .square_images import asset, svg
from . import replaced_styles


class Resources(Panel):
    def __init__(self, path, url):
        self.breaks = 0
        self.sources = []
        super().__init__(path, url)

    def handle_starttag(self, tag, attrs):
        if tag == "br" and not attrs and not self.stack:
            self.breaks += 1
            return
        if tag == "link" and dict(attrs).get("rel") == "bookmark":
            return
        super().handle_starttag(tag, attrs)

    def handle_data(self, data):
        if self.stack and data.strip().endswith(".") and not self.stack[-1].get("text"):
            self.stack[-1]["text"] = " ".join(data.split())
            return
        super().handle_data(data)

    def _image(self, source):
        if source.startswith("data:image/svg+xml,"):
            image = svg(source)
        elif source in ("support/40x20-green.png", "support/60x60-green.png"):
            image = asset(self.base / "css/css-flexbox" / source)
        else:
            raise ValueError("unknown resource")
        self.sources.append(replaced_styles.descriptor(self, source, *image))
        return image


def aspect(test, control, name, ref):
    boxes, expected, subjects, controls = [], [], [], []
    stream = iter(test.roots)
    for target, source in zip(control.roots, test.sources, strict=True):
        root = next(stream, None)
        if root is None or target["children"] or target.get("text"):
            raise ValueError("unexpected image reference")
        css = dict(target["style"])
        if css.pop("background", css.pop("background-color", None)) != "green":
            raise ValueError("reference must be green")
        cover = root["style"].get("z-index") == "-1"
        backdrop = root if cover else None
        if cover:
            if root["children"] or root["style"] != {**css, "position": "absolute",
                                                      "background-color": "red", "z-index": "-1"}:
                raise ValueError("unexpected backdrop")
            root = next(stream, None)
        if not root or root["style"]["display"] != "flex":
            raise ValueError("missing flex root")
        branch, = root["children"]
        nested = branch["tag"] != "img"
        image, = branch["children"] if nested else [branch]
        if (image["tag"] != "img" or image["style"] or image["fill"] != 0x008000 or
                nested and branch["style"].keys() != {"display", "height"} or
                nested and branch["style"]["display"] != "flex"):
            raise ValueError("expected a uniform nested image")
        native = dict(image["image"])
        if nested:
            native = dict(geometry(branch["style"]), flex=True, children=[native])
        boxes.append(dict(geometry(root["style"], False), available_width=test.available, children=[native]))
        border = px(css.get("border", "0").split()[0])
        if root["style"].get("border") != css.get("border"):
            raise ValueError("different outer borders")
        w, h = px(css["width"]), px(css["height"])
        outer = [0, 0, control.available if cover else w + 2 * border, h + 2 * border]
        expected.append([outer, *[[border, border, w, h] for _ in range(1 + nested)]])
        panel, fixed = replaced_styles.minimum(root, branch, image, source, backdrop, target)
        subjects.append(panel)
        controls.append(fixed)
    if next(stream, None) is not None:
        raise ValueError("extra subject")
    return [dict(kind="reftest", name=name, reference=ref, comparison="replaced-border-boxes",
                 boxes=boxes, expected=expected, surface=dict(replaced=subjects), replaced_controls=controls)]


def percentage(test, control, name, ref, browser):
    family, em = defaults(browser)
    host, = test.roots
    target, = control.roots
    node, = host["children"]
    label, = target["children"]
    s = target["style"]
    if (s.keys() != {"max-height", "overflow"} or s["overflow"] != "hidden" or
            host["style"] != {**s, "display": "flex", "flex-direction": "column", "-webkit-flex-direction": "column"}
            or label["style"] or label["text"] != node["text"] or node["style"].keys() != {"height"}
            or not node["style"]["height"].endswith("%")):
        raise ValueError("unknown percentage reference")
    fields = text_fields(dict(text=node["text"], default_family=family), {"font-size": f"{em}px"})
    root = dict(style="flex-direction:column", max_height=px(host["style"]["max-height"]),
                available_width=test.available, clip_overflow=True, scrollable_x=True, scrollable_y=True,
                children=[dict(geometry(node["style"]), **fields)])
    return [dict(kind="reftest", name=name, reference=ref, comparison="indefinite-height-label",
                 boxes=[root, dict(measure_text=True, **fields)], expected=[control.available, px(s["max-height"])],
                 surface=dict(line_runs=[dict(text=node["text"])]), line_runs_controls=[dict(text=label["text"])])]


def compare(case, results):
    actual, probe = results
    (x, y, w, h), = probe
    width, limit = case["expected"]
    if x or y or not 0 < w <= width or h <= 0:
        raise ValueError("unexpected standalone text metrics")
    goal = [[0, 0, width, min(h, limit)], [0, 0, width, h]]
    return dict(status="passed" if actual == goal else "failed", actual=actual, control=goal, probe=probe)
