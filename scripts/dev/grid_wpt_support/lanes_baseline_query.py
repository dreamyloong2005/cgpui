"""Retained baseline layout with a paint-only inline-size container query."""
import re

from . import boxes, diagram, reference
from .parsing_cases import case
from .reftest_edges import Document
from .reftest_header import stylesheet

PROGRAM = re.compile(r'\s*document\.body\.offsetTop;\s*document\.getElementById\("([\w-]+)"\)'
                     r'\.style\.width\s*=\s*"fit-content";\s*document\.documentElement\.classList'
                     r'\.remove\("reftest-wait"\);\s*')
CONDITION = re.compile(r'@container\s*\(\s*min-width\s*:\s*(\d+(?:\.\d+)?px)\s*\)\s*\{\s*'
                       r'#([\w-]+)\s*\{\s*background(?:-color)?\s*:\s*([a-zA-Z]+|#[a-fA-F0-9]{3,6})'
                       r'\s*;?\s*\}\s*\}\s*\Z')


def source(path, grid):
    fixture = Document(path, grid)
    nodes = fixture.nodes
    if (fixture.loose_text or fixture.stack or fixture.scripts_seen != 1 or len(fixture.scripts) != 1
            or fixture.document_attrs != {"html": {"class": "reftest-wait"}, "body": {}}
            or [node["parent"] for node in nodes] != [-1, 0, 1, 1, 3, 4]
            or any(n["tag"] != "div" or n["text"].strip(reference.SPACE)
                   or n["attrs"].keys() != {"id"} for n in nodes)
            or len({n["attrs"]["id"] for n in nodes}) != len(nodes)):
        raise ValueError("unexpected inline-size query tree")
    script = PROGRAM.fullmatch(fixture.scripts[0])
    css = "\n".join(fixture.css)
    rule = CONDITION.search(css)
    if (not script or script[1] != nodes[0]["attrs"]["id"] or not rule or rule[2] != nodes[-1]["attrs"]["id"]
            or not re.fullmatch(r'(?:\s*#[\w-]+\s*\{[^!@{}]*\})+\s*', css[:rule.start()])):
        raise ValueError("ambiguous query, resize or cascade")
    # Compute the conditional color on a separate, unselected sample.
    # The browser never evaluates the condition or lays out either tree.
    sample = dict(nodes[-1], parent=-1, attrs={"style": "background-color:" + rule[3]})
    return dict(selector="*", css=stylesheet([css[:rule.start()]]), nodes=[*nodes, sample],
                images=[], check_wrapper=True, baseline_query=boxes.px(rule[1]))


def request(doc, styles, other, css, ref):
    if len(styles) != 7 or len(css) != 1 or "baseline_query" in other:
        raise ValueError("unexpected inline-size query match")
    parent, grid, baseline, item, container, leaf, matched = (
        {k: v for k, v in s.items() if k != "selected"} for s in styles)
    if (parent.keys() != {"display", "width", "min-width", "max-width"} or parent["display"] != "flow-root"
            or grid.keys() != {"display", "grid-template-columns"} or grid["display"] != "grid-lanes"
            or not re.fullmatch(r"\d+(?:\.\d+)?%", grid["grid-template-columns"])
            or baseline.keys() != {"justify-self", "width", "height"} or baseline["justify-self"] != "baseline"
            or item or container.keys() != {"container-type", "height"} or container["container-type"] != "inline-size"
            or leaf.keys() != {"width", "height", "background-color"} or leaf["width"] != "100%"
            or leaf["height"] != container["height"] or matched.keys() != {"background-color"}):
        raise ValueError("unmodelled query style")
    context = {k.replace("-", "_"): boxes.px(parent[k]) for k in ("width", "min-width", "max-width")}
    context.update(grid_profile=1, threshold=doc["baseline_query"])
    if context["min_width"] > context["max_width"]:
        raise ValueError("inverted query constraints")
    first = dict(declarations=boxes.declarations(baseline, boxes.ITEM),
                 width=boxes.px(baseline["width"]), height=boxes.px(baseline["height"]))
    last = dict(width_percent=100, height=boxes.px(leaf["height"]))
    for key, style in (("fill", leaf), ("match", matched)):
        color = reference.color(style["background-color"])
        if not color:
            raise ValueError("expected an opaque query color")
        diagram.put_color(last, key, color)
    return case(doc["nodes"][1]["line"], "reftest", boxes.declarations(grid, boxes.GRID),
                "lane-baseline-query", context=context, children=[first, last], reference=ref,
                expected_rectangles=reference.rectangles(other["nodes"], css))
