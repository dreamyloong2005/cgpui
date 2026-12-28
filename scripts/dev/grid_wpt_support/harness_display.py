"""Map literal Grid display getters and JS assignments to native CSS queries."""
import re

from .definition_sources import Statements
from .harness_sources import Source
from .parsing_cases import case
from .parsing_literals import unquote


def _probe(doc, line, index, expected, mode):
    node = doc.nodes[index]
    if node["tag"] != "div" or doc.children[index]:
        raise ValueError("expected an empty div")
    style = doc.style(index, {"display", "float"})
    css = ";".join(k + ":" + v for k, v in style.items())
    parent = node["parent"]
    if parent < 0:
        if mode == "specified" and "style" not in node["attrs"]:
            raise ValueError("inline getter on stylesheet-only declaration")
        if set(style) != {"display"}:
            raise ValueError("expected a single grid display")
        return case(line, mode, css, "display", expected)
    ancestor = doc.style(parent, {"display"})
    if mode != "computed" or doc.nodes[parent]["parent"] != -1:
        raise ValueError("unsupported nested display context")
    return case(line, "item-display", css, "display", expected,
                underlying="display:" + ancestor["display"])


def extract(path):
    doc = Source(path)
    script = Statements(doc.code, doc.line)
    helpers = {"testComputedStyleDisplay": "computed"}
    if path.name == "grid-support-display-001.html":
        script.expect("""function testStyleDisplay(element, value) {
          assert_equals(element.style.display, value, "Style display should be '" + value + "'");
        }""")
        helpers["testStyleDisplay"] = "specified"
    script.expect("""function testComputedStyleDisplay(element, value) {
      assert_equals(getComputedStyle(element).getPropertyValue("display"), value,
                    "getComputedStyle() display should be '" + value + "'");
    }""")
    while script.take("var"):
        var = script.pop()
        if not re.fullmatch(r"[a-zA-Z]\w*", var):
            raise ValueError("invalid alias")
        script.expect("=document.getElementById(")
        index = doc.ids[unquote(script.pop())]
        script.expect(");")
        if script.take(var):
            script.expect(".style.display=")
            value = unquote(script.pop())
            script.expect(";")
            if doc.styles[index] or not re.fullmatch(r"[a-z-]+", value):
                raise ValueError("unsupported display assignment")
            doc.styles[index] = {"display": value}
            doc.nodes[index]["attrs"]["style"] = "display:" + value
        script.expect("test(function(){")
        while not script.take("}"):
            line = script.lines[script.pos]
            mode = helpers[script.pop()]
            script.expect("(" + var + ",")
            expected = unquote(script.pop())
            script.expect(");")
            yield _probe(doc, line, index, expected, mode)
        script.expect(",")
        unquote(script.pop())
        script.expect(");")
    if script.pos != len(script.tokens):
        raise ValueError("unexpected display statements")


def _minimums(doc, index, line, expected):
    target = doc.style(index, {"display", "min-width", "min-height"})
    declarations = ";".join(k + ":" + v for k, v in target.items() if k != "display")
    path = []
    while index >= 0:
        node = doc.nodes[index]
        style = target if not path else doc.style(index, {"display"})
        if node["tag"] != "div" or "\x1e" in style.get("display", ""):
            raise ValueError("unexpected CSS box or display value")
        path.append("display:" + style.get("display", "block"))
        index = node["parent"]
    for prop in ("min-width", "min-height"):
        yield case(line, "item-minimum", declarations, prop, expected,
                   underlying="\x1e".join(reversed(path)))


def minimums(path):
    doc = Source(path)
    script = Statements(doc.code, doc.line)
    script.expect("const tests=[")
    tests = []
    while not script.take("]"):
        line = script.lines[script.pos]
        data = script.value(0)
        if (not isinstance(data, dict) or set(data) != {"description", "computed"} or
                not all(isinstance(x, str) for x in data.values())):
            raise ValueError("expected minimum-size literals")
        tests.append((line, data["computed"]))
        if script.take("]"):
            break
        script.expect(",")
    script.expect(""";const testElements=document.querySelectorAll(".min-wh");
      let testNo=0;
      for (let testElement of testElements) {
        test(() => {
          assert_equals(getComputedStyle(testElement).minWidth, tests[testNo].computed);
          assert_equals(getComputedStyle(testElement).minHeight, tests[testNo].computed);
        }, tests[testNo].description);
        testNo++;
      }""")
    items = [i for i, n in enumerate(doc.nodes) if "min-wh" in n["attrs"].get("class", "").split()]
    if script.pos != len(script.tokens) or len(items) != len(tests):
        raise ValueError("unexpected minimum-size statements or target count")
    for index, (line, expected) in zip(items, tests, strict=True):
        yield from _minimums(doc, index, line, expected)
