"""Size containment of native empty multiple-select list viewports."""
import math
import re

from . import boxes, lanes_phases, reference, viewport
from .definition_sources import Statements
from .measurements import metrics
from .parsing_cases import case

NAME = "grid-lanes/intrinsic-sizing/grid-lanes-contain-intrinsic-size-009.html"
AXES = ("width", "height")
CLIENT = {"data-expected-client-" + k for k in AXES}
INNER = {"contain-intrinsic-" + k for k in AXES}
FRAME = reference.BORDER | {"margin-" + side for side in reference.SIDES}
LIST = FRAME | {"display", "box-sizing", "align-items", "overflow-x", "overflow-y", "font-size",
                "font-family", "white-space", "vertical-align", "background-color", "border-radius"}


class Document(lanes_phases.Document):
    def handle_starttag(self, tag, attrs):
        if tag != "select":
            return super().handle_starttag(tag, attrs)
        data = dict(attrs)
        if (data.keys() - CLIENT - {"multiple", "size", "id", "class"} or "multiple" not in data or
                len(data) != len(attrs) or self.stack):
            raise ValueError("expected independent list boxes")
        super().handle_starttag("div", attrs)
        node = self.nodes[-1]
        node["tag"] = tag
        node["attrs"]["multiple"] = ""
        if "size" in data:
            node["attrs"]["size"] = data["size"] or ""

    def handle_endtag(self, tag):
        if tag != "select":
            return super().handle_endtag(tag)
        if not self.stack or self.nodes[self.stack.pop()]["tag"] != tag:
            raise ValueError("unexpected select close tag")


def stages(document):
    if (document.changes or any(document.document_attrs.values()) or len(document.scripts) != 1 or
            any("[" in css for css in document.css) or
            len(document.nodes) < 2 or any(n["tag"] != "select" or n["text"].strip()
                                           for n in document.nodes)):
        raise ValueError("expected empty multiple-select lists")
    s = Statements(document.scripts[0], 1)
    s.expect('''const reference = document.getElementById("reference");
                const normalWidth = reference.clientWidth;
                for (let test of document.querySelectorAll(".test.cis-width")) {
                  reference.size = test.size || 4;
                  test.dataset.expectedClientHeight = reference.clientHeight;
                }
                for (let test of document.querySelectorAll(".test.cis-height")) {
                  test.dataset.expectedClientWidth = normalWidth;
                }
                checkLayout('.test');''')
    if s.pos != len(s.tokens):
        raise ValueError("additional multiple-select driver statements")
    return [(".test", document.nodes)]


def control(node, style):
    context = dict(lane_list=1, grid_profile=1, em=boxes.px(style.get("font-size", "16px")),
                   declarations=style.get("font-family", "").strip('"'))
    if "size" in node["attrs"]:
        value = node["attrs"]["size"]
        if not re.fullmatch(r"\d{1,4}", value) or not 2 <= int(value) <= 1000:
            raise ValueError("invalid list box size")
        context.update(list_rows=int(value))
    return context


def probes(nodes, styles):
    viewport.origin(styles)
    if (len(styles) != len(nodes) or nodes[0]["attrs"].get("id") != "reference" or
            metrics(nodes[0]) or styles[0].keys() - LIST or styles[0].get("display") != "inline-block"):
        raise ValueError("missing uncontained reference list")
    original = control(nodes[0], styles[0])
    for node, style in zip(nodes[1:], styles[1:], strict=True):
        classes = set(node["attrs"].get("class", "").split())
        if ("id" in node["attrs"] or style.keys() - LIST - INNER - {"selected", "contain"} or
                not style.get("selected") or style.get("display") != "grid-lanes" or
                style.get("contain") != "size" or not style.keys() & INNER or
                classes not in ({"test", "cis-both"}, {"test", "cis-width"}, {"test", "cis-height"})):
            raise ValueError("unsupported contained multiple-select item")
        context = control(node, style)
        output = case(node["line"], "geometry", boxes.declarations(style, {"display"}),
                      "list-viewport", context=context, checks=[])
        for key in AXES:
            name = "contain-intrinsic-" + key
            if name in style:
                context["inner_" + key] = boxes.px(style[name])
            attr = "data-expected-client-" + key
            check = dict(mode="offset", index=0, key=key, attribute=attr, line=node["line"])
            if ("cis-height" if key == "width" else "cis-width") in classes:
                if attr in node["attrs"]:
                    raise ValueError("ambiguous list reference")
                ref = dict(original)
                if key == "height":
                    ref["list_rows"] = context.get("list_rows", 4)
                output["reference_case"] = case(nodes[0]["line"], "geometry", "", "list-reference", context=ref)
                check.update(from_reference=True)
            else:
                value = node["attrs"].get(attr, "")
                if not re.fullmatch(r"\d{1,7}", value):
                    raise ValueError("missing authored client size")
                check.update(authored=value, value=int(value))
            output["checks"].append(check)
        yield output


def resolve_reference(probe, references):
    """Assign the dynamic dataset attribute from a separate uncontained native layout."""
    if len(references) != 1 or references[0][0] != "ok":
        raise ValueError("missing native list reference measurement")
    rect, _, edges = references[0][1].partition(":")
    numbers = list(map(float, rect.split()))
    if (len(numbers) != 4 or len(edges.split()) != 8 or any(float(s) != 0 for s in edges.split())
            or not all(math.isfinite(n) and n >= 0 for n in numbers) or numbers[3] <= 0):
        raise ValueError("invalid native list reference viewport")
    check, = [q for q in probe["checks"] if q.get("from_reference")]
    expected = math.floor(numbers[2 + AXES.index(check["key"])] + .5)
    check.update(authored=str(expected), value=expected)
    probe["reference_viewport"] = numbers[2:]
