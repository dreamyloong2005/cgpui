"""Literal parent-template mutation after flushing a nested lane tree."""
import re

from .reftest_edges import Document
from .reftest_header import stylesheet

PATH = re.compile(r"grid-lanes/subgrid/grid-lanes-subgridded-to-grid-lanes/track-sizing/"
                  r"column-auto-placed-subgrid-standalone-rows-\d+\.html")
PROGRAM = re.compile(
    r'\s*requestAnimationFrame\(\(\) => \{\s*document\.body\.offsetHeight;\s*'
    r'document\.querySelector\("\.root"\)\.style\.gridTemplateColumns\s*=\s*'
    r'"([1-9]\d*px(?: [1-9]\d*px){1,63})";\s*'
    r'document\.documentElement\.classList\.remove\("reftest-wait"\);\s*\}\);\s*')


def source(path, grid):
    doc = Document(path, grid)
    css = stylesheet(doc.css)
    if (doc.loose_text or doc.special or doc.stack or doc.scripts_seen != 1 or len(doc.scripts) != 1
            or doc.document_attrs != {"html": {"class": "reftest-wait"}}
            or not (change := PROGRAM.fullmatch(doc.scripts[0]))):
        raise ValueError("unsupported lane track mutation")
    # Inline style wins over these simple class rules. Removing the wait
    # class cannot have a secondary effect on any of the descendants.
    if (not re.fullmatch(r"(?:\s*(?:body|\.[\w-]+)\s*\{[\w\s:;/-]*\})+\s*", css)
            or "reftest-wait" in css or not doc.nodes or doc.nodes[0]["attrs"] != {"class": "root"}
            or any(n["tag"] != "div" or n["text"].strip() or n["attrs"].keys() - {"class"}
                   or (i and (n["parent"] < 0 or "root" in n["attrs"].get("class", "").split()))
                   for i, n in enumerate(doc.nodes))):
        raise ValueError("ambiguous lane mutation cascade")
    return dict(selector="*", css=css, nodes=doc.nodes, images=[], check_wrapper=True,
                lane_update="grid-template-columns:" + change[1])


def request(test, styles, ref, ref_styles, name, change, flush, build):
    before = styles[0].get("grid-template-columns", "")
    if not re.fullmatch(r"[1-9]\d*px(?: [1-9]\d*px){1,63}", before) or before == change.split(":")[1]:
        raise ValueError("expected a definite track redistribution")
    result = build(test, styles, ref, ref_styles, name, flush, lanes=True)
    if (not result["context"].get("lane_nested_columns") or not result.get("reference_case")
            or result.get("property") or result.get("backdrop")):
        raise ValueError("expected native nested lanes and an independent static match")
    result.update(property="lane-track-update", to=change)
    return result
