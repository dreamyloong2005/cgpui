"""Read the WPT scrollbar calibration, keeping the probe and test roots independent."""
import re

from grid_wpt_support.layout_phases import Stages
from grid_wpt_support.parsing_literals import unquote


def _minima(s):
    s.expect("""function verticalScrollbarWidth() {
        const probe = document.createElement("div");
        probe.style.cssText =""")
    css = unquote(s.pop())
    if not re.fullmatch(r"position:absolute;visibility:hidden;width:\d+px;height:\d+px;overflow-y:scroll;", css):
        raise ValueError("unsupported scrollbar probe")
    s.expect(""";document.body.appendChild(probe);
        const w = probe.offsetWidth - probe.clientWidth;
        probe.remove();return w;}
        const SCROLLBAR = verticalScrollbarWidth();""")
    constants = {}
    for name in ("INTRINSIC_HEIGHT", "SHRUNK_HEIGHT", "BASE_WIDTH"):
        s.expect(f"const {name} =")
        constants[name] = int(s.pop())
        s.expect(";")
    tests = {}
    while s.take("test"):
        s.expect("(()=>{const item = document.querySelector(")
        which = re.fullmatch(r"#([\w-]+) > \*", unquote(s.pop()))
        if not which:
            raise ValueError("not a direct flex item")
        parent = s.nodes.index(s.by_id(which[1]))
        child, = (i for i, n in enumerate(s.nodes) if n["parent"] == parent)
        if child in tests:
            raise ValueError("repeated scroll assertion")
        s.expect(");assert_equals(item.offsetHeight,")
        h = constants[s.pop()]
        s.expect(',"offsetHeight");assert_equals(item.offsetWidth,')
        w = constants[s.pop()]
        gutter = s.take("+")
        if gutter:
            s.expect("SCROLLBAR")
        s.expect(',"offsetWidth");')
        checks = [dict(operation="offset", axis=1, value=h), dict(operation="offset", axis=0, value=w, gutter=gutter)]
        if s.starts("assert_equals("):
            s.expect('assert_equals(item.scrollWidth,item.clientWidth,"no horizontal overflow");')
            checks.append(dict(operation="client", axis=0))
        tests[child] = checks
        s.expect("},")
        unquote(s.pop())
        s.expect(");")
    probe = len(s.nodes)
    s.nodes.append(dict(tag="div", parent=-1, line=1, attrs=dict(style=css), text=""))
    return probe, tests


def _overflow(s):
    s.expect("""var measure=document.getElementById('measure');
        var scrollbarSize=measure.offsetWidth-measure.clientWidth;
        var nodes=document.getElementsByClassName("to-be-checked");
        for(var i=0;i<nodes.length;i++){
            var node=nodes[i];var size=""")
    size = int(s.pop())
    s.expect(""";if(node.hasAttribute("check-height")){
            var height=node.hasAttribute("check-accounts-scrollbar")?scrollbarSize:0;
            node.setAttribute("data-expected-height",size+height);
        } else {
            var width=node.hasAttribute("check-accounts-scrollbar")?scrollbarSize:0;
            node.setAttribute("data-expected-width",size+width);
        }}checkLayout('.flexbox, .inline-flexbox')""")
    tests = {}
    for node in s.by_class("to-be-checked"):
        attrs = node["attrs"]
        if not ({"flexbox", "inline-flexbox"} & set(attrs.get("class", "").split())):
            raise ValueError("unexpected scroll selector")
        tests[s.nodes.index(node)] = [dict(operation="offset", axis=int("check-height" in attrs),
                                           value=size, gutter="check-accounts-scrollbar" in attrs)]
    if any(key.startswith("data-") for n in s.nodes for key in n["attrs"]):
        raise ValueError("extra checkLayout metric")
    return s.nodes.index(s.by_id("measure")), tests


def calibrated(program, nodes):
    s = Stages([program], nodes)
    probe, tests = _minima(s) if s.starts("function verticalScrollbarWidth") else _overflow(s)
    if not tests or s.pos != len(s.tokens):
        raise ValueError("unexpected calibrated scroll program")
    return dict(scroll_targets=list(tests), scroll_probe=probe, scroll_assertions=tests), s.nodes


def measure_probe(source, styles, native_tree, body):
    nodes = source["nodes"]
    index = source["scroll_probe"]
    end = index + 1
    while end < len(nodes) and nodes[end]["parent"] >= index:
        end += 1
    if nodes[index]["parent"] != -1 or "width" not in styles[index] or "height" not in styles[index]:
        raise ValueError("non-local scrollbar probe")
    # These fixed-size probes are normal blocks, not Flex containers.
    nodes[index]["block_host"] = True
    return native_tree(nodes, styles, index, end, body)
