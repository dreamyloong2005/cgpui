"""Read inert scroll extent matrices and direct CSSOM assertions from WPT."""
from itertools import product

from grid_wpt_support.layout_phases import Stages
from grid_wpt_support.parsing_literals import unquote


def _complete(s):
    if s.pos != len(s.tokens):
        raise ValueError("extra scroll assertions")


def scroll_matrix(s, onload):
    if not onload and s.starts("window.onload = function(){checkLayout("):
        s.expect("window.onload = function(){")
        s.read_check()
        s.expect("""; Array.prototype.forEach.call(document.querySelectorAll(".flexbox"),
                     function(element){element.scrollTop=""")
        int(s.pop())  # Cosmetic scroll runs after checkLayout, never an input.
        s.expect(";});};")
        _complete(s)
        return s.observations[0][0], s.nodes, None
    if not s.starts("const writingModes"):
        return None
    if onload != "checkLayout('.container')" or s.nodes:
        raise ValueError("unexpected scroll matrix selection")
    dimensions = []
    for var in ("writingMode", "direction", "flexDirection", "flexWrap"):
        s.expect(f"const {var}s =")
        dimensions.append(s.value(0))
        s.expect(";")
    line = s.lines[s.pos]
    s.expect("""for (let writingMode of writingModes) {
      for (let direction of directions) {
       for (let flexDirection of flexDirections) {
        for (let flexWrap of flexWraps) {
          let container = document.createElement('div');
          container.className = 'container';
          container.style.writingMode = writingMode;
          container.style.direction = direction;
          container.style.flexDirection = flexDirection;
          container.style.flexWrap = flexWrap;
          for(let i = 0; i <""")
    count = int(s.pop())
    if not 1 <= count <= 100:
        raise ValueError("scroll matrix item count")
    s.expect("""; i++) {
            let item = document.createElement('div');
            item.className = 'item';
            item.textContent = (i+1);
            container.appendChild(item);
          }
          let bias =""")
    horizontal = s.starts("writingMode")
    if horizontal:
        s.expect("writingMode == 'horizontal-tb'; if(flexWrap != 'nowrap'){bias=!bias;}")
    else:
        s.expect("flexWrap != 'nowrap';")
    s.expect("if(flexDirection == 'row' || flexDirection == 'row-reverse'){bias=!bias;}")
    expected = {}
    for axis in ("width", "height"):
        key = "data-expected-scroll-" + axis
        s.expect(f"container.setAttribute('{key}', bias ?")
        yes = int(s.pop())
        s.expect(":")
        expected[key] = (int(s.pop()), yes)
        s.expect(");")
    s.expect("document.body.appendChild(container);}}}}")
    _complete(s)
    for mode, direction, flow, wrap in product(*dimensions):
        bias = (horizontal and mode == "horizontal-tb") ^ (wrap != "nowrap") ^ (flow in ("row", "row-reverse"))
        style = f"writing-mode:{mode};direction:{direction};flex-direction:{flow};flex-wrap:{wrap}"
        attrs = {k: str(v[bias]) for k, v in expected.items()}
        attrs.update({"class": "container", "style": style})
        root = len(s.nodes)
        s.nodes.append(dict(tag="div", attrs=attrs, parent=-1, text="", line=line))
        for i in range(count):
            s.nodes.append(dict(tag="div", attrs={"class": "item"}, parent=root, text=str(i + 1), line=line))
    return ".container", s.nodes, None


def scroll_program(program, nodes):
    s = Stages([program], nodes)
    if s.starts("var hbox"):
        s.expect("var hbox=document.querySelector('.hbox');test(function(){")
        s.expect("assert_equals(hbox.parentNode.clientHeight,hbox.parentNode.scrollHeight);")
        s.expect("assert_equals(hbox.clientHeight,hbox.scrollHeight);},")
        node, = s.by_class("hbox")
        targets = [node["parent"], s.nodes.index(node)]
        expected = dict(axis=1, operation="client")
    else:
        s.expect("test(function(t){const flexBox=document.querySelector('.flexBox');")
        s.expect("assert_less_than_equal(flexBox.scrollWidth,")
        expected = dict(axis=0, operation="le", value=int(s.pop()))
        s.expect(");},")
        node, = s.by_class("flexBox")
        targets = [s.nodes.index(node)]
    unquote(s.pop())
    s.expect(");")
    _complete(s)
    return dict(scroll_targets=targets, scroll_assertion=expected)
