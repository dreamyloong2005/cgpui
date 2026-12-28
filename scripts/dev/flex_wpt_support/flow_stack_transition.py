"""Retain authored child order across a non-Flex to Flex display change."""
import re

from .flow_stack_source import leaf, rect
from .flows_source import Panel, cascade


class Transition(Panel):
    def __init__(self, path, url):
        self.helpers = []
        super().__init__(path, url)

    def handle_starttag(self, tag, attrs):
        if tag == "html" and dict(attrs) == {"class": "reftest-wait"}:
            return
        if tag == "script" and dict(attrs).keys() == {"src"}:
            self.helpers.append(dict(attrs)["src"])
            self.section = "script"
            return
        if tag in ("math", "mi", "mtext"):
            super().handle_starttag("div", attrs)
            self.stack[-1]["tag"] = tag
            return
        super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag in ("math", "mi", "mtext") and self.stack[-1]["tag"] == tag:
            self.stack[-1]["tag"] = "div"
            tentative = self.stack[-1]
            super().handle_endtag("div")
            tentative["tag"] = tag
            return
        super().handle_endtag(tag)


def _children(nodes):
    for n in nodes:
        if n["style"] == {"display": "contents"}:
            if n.get("text") or not n["children"]:
                raise ValueError("empty contents")
            yield from _children(n["children"])
        else:
            yield n


def transition(path, row, ref):
    if row["urls"] != ["/css/css-flexbox/" + path.name] or any(v["metadata"] for v in row["variants"]):
        raise ValueError("unexpected input")
    test = Transition(path, row["urls"][0])
    control = Panel(path.parents[2] / ref[1:], ref)
    if (test.refs != row["references"] or control.refs or test.caption != control.caption or test.styles or
            test.helpers != ["/common/reftest-wait.js", "/common/rendering-utils.js"]):
        raise ValueError("mismatched display change")
    script, = test.scripts
    if re.sub(r"\s+", "", script) != 'waitForAtLeastOneFrame().then(()=>{target.style.display="flex";takeScreenshot();});':
        raise ValueError("unrecognized display script")
    cascade(test, 16)
    cascade(control, 16)
    block, = control.roots
    if block["children"] or block.get("text") or block["style"].keys() != {"width", "height", "background-color"}:
        raise ValueError("unexpected solid reference")
    host, = test.roots
    if host["tag"] != "math":
        raise ValueError("not a math host")
    if host["style"] == {"display": "block"}:
        host, = host["children"]
    if host["attrs"] != {"id": "target"} or host["style"] or host.get("text"):
        raise ValueError("unknown mutation target")
    items, ink = zip(*(leaf(n) for n in _children(host["children"])))
    box = dict(flex=True, style="display:flex", available_width=test.available, children=list(items))
    return dict(kind="stack", mode="display", comparison="native-display-transition-rgb",
                boxes=[box], layers=[list(ink)], expected=[rect(block["style"])])
