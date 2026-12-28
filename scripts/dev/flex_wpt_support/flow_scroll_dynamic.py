"""Retained scroll shells. Recognize complete scripts; never execute upstream JS."""
import re
from copy import deepcopy

from .flow_scroll_boxes import metrics, native
from .position_style import px


def _resize(test, ref):
    host, = test.roots
    item, = host["children"]
    outer, = item["children"]
    inner, = outer["children"]
    target, = ref.roots
    scroll, = target["children"]
    if (test.scripts or test.pseudo or inner["style"] != scroll["style"]
            or inner["style"] != {"overflow": "scroll", "height": "100%"}
            or outer["style"].get("overflow") != "hidden"):
        raise ValueError("unsupported clipped scroll shell")
    labels = [v["text"] for v in scroll["children"]]
    if (not labels or labels != [v["text"] for v in inner["children"]] or
            any(v["style"] or v["children"] for v in inner["children"] + scroll["children"])):
        raise ValueError("different scrolling labels")
    w, h = (px(target["style"][k]) for k in ("width", "height"))
    box, control = native(host), native(target)
    control.update(block_host=True, flow_root=True)
    return [dict(kind="flows", comparison="scroll-clipped-labels", boxes=[box, control],
                 expected=[0, 0, w, h], labels=labels), metrics(box, 0), metrics(box, 2)]


def _zero(test, ref, script):
    square, flex = test.roots
    item, = flex["children"]
    child, = item["children"]
    target, = ref.roots
    if (script != "varitem=document.getElementById('item');item.offsetHeight;item.style.width=0;"
            or item["attrs"].get("id") != "item" or item["style"]["overflow"] != "auto"
            or test.pseudo.get("background") != "red" or px(test.pseudo["width"]) <= 0 or not child.get("text")
            or square["children"] or target["children"] or square["style"]["background"] != target["style"]["background-color"]):
        raise ValueError("unsupported zero-width mutation")
    green = native(square)
    green.update(block_host=True)
    before = native(flex)
    before.update(available_width=test.available)
    after = deepcopy(before)
    after["children"][0]["width"] = 0
    w, h = px(target["style"]["width"]), px(target["style"]["height"])
    return [dict(kind="flows", comparison="scroll-zero-width", before=[green, before], boxes=[green, after],
                 expected=[0, 0, w, h]), metrics(after, 1, heights=(px(child["style"]["height"]), px(item["style"]["height"])))]


def _freeze(test, ref, script):
    flex, = test.roots
    nested, target = flex["children"]
    label, = nested["children"]
    control, = ref.roots
    leaf, = control["children"]
    if (script != "document.body.offsetTop;document.getElementById('target1').innerText='';"
                  "document.getElementById('target2').style.display='';" or test.pseudo or
            label["attrs"]["id"] != "target1" or target["attrs"]["id"] != "target2" or not label.get("text")
            or control["style"]["overflow"] != target["style"]["overflow"] or target["style"]["display"] != "none"
            or target["children"][0]["style"] != leaf["style"] or leaf["children"]):
        raise ValueError("unsupported abspos reveal")
    before = native(dict(flex, children=[nested]))
    before.update(available_width=test.available)
    target["style"].pop("display")
    after = native(flex)
    after.update(available_width=test.available)
    # Retain the run and clear its text metrics; the element has an explicit zero width.
    after["children"][0]["children"][0] = dict(width=0, min_content=0, max_content=0, line_height=0, word_0=0)
    w, h, ph = px(control["style"]["width"]), px(control["style"]["height"]), px(leaf["style"]["height"])
    from . import scroll_fixed_ink_control, scroll_fixed_ink_source
    cleared = dict(nested, children=[dict(label, text="")])
    live = dict(flex, children=[cleared, target])
    brushes = list(scroll_fixed_ink_source.items(live))
    return [dict(kind="flows", comparison="scroll-reveal", before=[before], boxes=[after],
                 surface=dict(scroll_fixed=[brushes]), scroll_fixed_controls=[scroll_fixed_ink_control.plan(control, 2, 0)],
                 expected=[[0, 0, w, h], [0, 0, w, ph]]), metrics(after, 3, heights=(ph, h))]


def collect(test, ref, name):
    if not test.scripts:
        return _resize(test, ref)
    code, = test.scripts
    if re.search(r"'[^']*\s[^']*'", "".join(re.findall(r"'[^']*'", code))):
        raise ValueError("unsupported whitespace in mutation literal")
    script = re.sub(r"\s+", "", code)
    return (_zero if name.startswith("overflow-") else _freeze)(test, ref, script)


def compare(case, results):
    kind = case["comparison"]
    if kind == "scroll-clipped-labels":
        actual, control = results
        ok = (len(control) == len(case["labels"]) + 2 and actual[3:] == control[1:] and
              all(f == case["expected"] for f in actual[:4]) and actual[-1][1] >= actual[3][3])
    elif kind == "scroll-zero-width":
        (green,), (_, item, label) = results
        ok = green == case["expected"] and not item[2] and item[3] > 0 and label[3] > item[3]
    else:
        (host, nested, text, scroll, leaf), = results
        ok = not text[3] and [scroll, leaf] == case["expected"]
    return dict(status="passed" if ok else "failed", actual=results)
