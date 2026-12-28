"""Single-line block and anonymous items at a Grid formatting boundary."""
from hashlib import sha256
import re

from . import boxes, cascade
from .fixtures import Fixture
from .measurements import Layout, metrics
from .parsing_cases import case

DIGESTS = {
    "grid-model/grid-container-ignores-first-letter-001.html":
        "2705fdc4a2502d9e7627da2a3e7fea79c7b63d12805fb1f5f8fa27235c0571b5",
    "grid-model/grid-container-ignores-first-line-001.html":
        "4864b53e4b64baccac2efc95bc62cd7de09879eae1402cdd988aa9bb73bf3d37",
    "grid-model/grid-item-accepts-first-letter-001.html":
        "a724242855a0b1bb616451369f672ee1d4a24dad1fd10325823077171c9be3aa",
    "grid-model/grid-item-accepts-first-line-001.html":
        "24599b6a3f894ce21430069513a71d8895a69240fb51f76292497a30b268b130",
}


def _scope(node, rules):
    names = node["attrs"].get("class", "").split()
    return {"first_" + pseudo: boxes.px(length) for name, pseudo, length in rules if name in names}


def _text(node, style):
    s = node["text"].strip()
    if not re.fullmatch(r"[A-Za-z .]{1,48}", s):
        raise ValueError("expected short first-line text")
    box = dict(text_em=boxes.px(style.get("font-size", "16px")))
    if "line-height" in style:
        box["line_height"] = boxes.px(style["line-height"])
    return box | {f"text_char_{i}": ord(c) for i, c in enumerate(s)}


def probes(nodes, styles, rules):
    layout = Layout(nodes, styles)
    covered = set()
    for root, style in enumerate(styles):
        if style.get("display") not in ("grid", "inline-grid"):
            continue
        node = nodes[root]
        parent = node["parent"]
        wrapper = dict(width=784)
        after = []
        if parent >= 0:
            if nodes[parent]["parent"] >= 0 or layout.children[parent][0] != root:
                raise ValueError("unexpected first-line wrapper")
            wrapper.update(_scope(nodes[parent], rules))
            after = layout.children[parent][1:]
        if len(after) > 1:
            raise ValueError("unexpected first-line sibling")
        children = layout.children[root]
        indices = [root, *children]
        items = [_scope(nodes[i], rules) | _text(nodes[i], styles[i]) for i in children]
        if not items:
            items = [dict(_text(node, style), anonymous=True)]
            indices.append(None)
        elif node["text"].strip():
            raise ValueError("mixed first-line box")
        box = boxes.root_box(style, {"width": "784px"}) | _scope(node, rules)
        box.update(template=boxes.template(style), children=items)
        checks = []
        for idx, i in enumerate(indices + after, 1):
            if i not in layout.active:
                continue
            attrs = metrics(nodes[i])
            if i in covered or attrs.keys() != {"data-expected-height"}:
                raise ValueError("unexpected first-line measurement")
            covered.add(i)
            height = attrs["data-expected-height"]
            checks.append(dict(attribute="data-expected-height", index=idx, key="height",
                               value=float(height), authored=height, mode="offset", line=nodes[i]["line"]))
        if not checks:
            raise ValueError("no first-line measurements")
        yield case(node["line"], "geometry", property="first-line-height", context=wrapper, checks=checks,
                   children=[box, *[_scope(nodes[i], rules) | _text(nodes[i], styles[i]) for i in after]])
    if not covered or covered != layout.active:
        raise ValueError("incomplete first-line probes")


def cases(grid, name, browser):
    path = grid / name
    if sha256(path.read_bytes()).hexdigest() != DIGESTS.get(name):
        raise ValueError("unreviewed first-line fixture")
    fixture = Fixture(path, grid)
    (selector, nodes), = fixture.stages()
    css = "\n".join(fixture.css)
    rules = re.findall(r"\.([\w-]+)::first-(line|letter)\s*\{\s*line-height:\s*(\d+px);", css)
    if not rules or len(rules) != css.count("::first-"):
        raise ValueError("untranslated first-line rule")
    styles, = cascade.computed_styles([dict(nodes=nodes, css=css, selector=selector)], browser)
    return list(probes(nodes, styles, rules))
