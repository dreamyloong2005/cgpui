"""Forced layout and innerText mutation; measure the same retained scroll host."""
from copy import deepcopy
import re

from .flow_overflow_boxes import native
from .geometry_text import text_fields
from .position_style import px
from .reference_labels import defaults


def collect(test, control, browser):
    host, = test.roots
    row, = host["children"]
    item, = row["children"]
    port, = item["children"]
    history, = port["children"]
    script, = test.scripts
    ref, = control.roots
    css = ref["style"]
    mutation = re.fullmatch(r"\s*function runTest\(\) \{\s*var historyEl = document\.getElementById\('([\w-]+)'\);"
                            r"\s*historyEl\.offsetWidth;\s*historyEl\.innerText = '((?:\\n)+)';\s*\};\s*", script)
    if (not mutation or history["attrs"] != {"id": mutation[1]} or history["children"] or history.get("text")
            or host.get("breaks") or history["style"] or test.body.keys() != {"width", "height"} or
            host["style"]["display"] != "flex" or row["style"]["display"] != "flex" or
            port["style"]["overflow-y"] != "auto" or ref["children"] or "text" in ref or
            css.keys() != {"width", "height", "overflow-x", "overflow-y"} or
            css["overflow-x"] != "hidden" or css["overflow-y"] != "scroll"):
        raise ValueError("unrecognized history mutation")
    family, em = defaults(browser)
    blank = text_fields(dict(text=" ", anonymous_run=True, default_family=family), {"font-size": f"{em}px"})
    del blank["text_nbsp"]
    box = native(host)
    box.update(available_width=px(test.body["width"]), available_height=px(test.body["height"]))
    leaf = box
    for _ in range(4):
        leaf, = leaf["children"]
    before = deepcopy(box)
    empty = before
    for _ in range(4):
        empty, = empty["children"]
    empty.update(min_content=0, max_content=0, line_height=0, word_0=0)
    leaf.update(blank, text_blank_lines=mutation[2].count("\\n"))
    checks = [dict(target=0, axis=i, operation=op, value=px(css[k]))
              for i, k in enumerate(("width", "height")) for op in ("offset", "size")]
    checks.append(dict(target=0, axis=0, operation="client"))
    unchanged = dict(kind="scroll", box=before, indices=[3],
                     expected=[*checks, dict(target=0, axis=1, operation="client")])
    updated = dict(kind="scroll", box=box, before=before, indices=[3],
                   paint_scroll=True, scroll_control=dict(size=[px(css[k]) for k in ("width", "height")],
                                                          breaks=ref["breaks"]),
                   line_probe=dict(blank, measure_text=True, text_blank_lines=1),
                   expected=[*checks, dict(target=0, axis=1, operation="lines", value=ref["breaks"])])
    return [unchanged, updated]
