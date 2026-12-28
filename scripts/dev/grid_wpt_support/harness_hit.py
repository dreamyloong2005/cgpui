"""Single-left-float Grid hit-test fixture, with native overlap validation."""
from .boxes import dimensions, root_box
from .definition_sources import Statements
from .harness_sources import Source
from .parsing_cases import case
from .parsing_literals import unquote


def extract(path):
    doc = Source(path)
    if (doc.css or [n["parent"] for n in doc.nodes] != [-1, 0, 1, 0] or
            any(n["tag"] != "div" for n in doc.nodes)):
        raise ValueError("expected two grid items and a float")
    grid = doc.style(0, {"display"})
    host = doc.style(1, {"height"})
    leaf = doc.style(2, {"float", "background", "height", "width"})
    sibling = doc.style(3, {"background", "height"})
    if grid.get("display") != "grid" or leaf.get("float") != "left":
        raise ValueError("expected left float within a grid item")
    boxes = [dimensions(s) for s in (host, leaf, sibling)]
    if (any(b.get("height", 0) <= 0 for b in boxes) or
            not 0 < boxes[1].get("width_percent", 0) <= 100):
        raise ValueError("unexpected grid item or float size")
    script = Statements(doc.code, doc.line)
    script.expect("test(()=>{")
    line = script.lines[script.pos]
    script.expect("assert_equals(document.elementFromPoint(")
    x, y = script.sequence(")")
    if not isinstance(x, int) or not isinstance(y, int) or not (0 <= x < 800 and 0 <= y < 600):
        raise ValueError("expected point in WPT viewport")
    script.expect(",document.getElementById(")
    target = doc.ids[unquote(script.pop())]
    script.expect("));});")
    if script.pos != len(script.tokens):
        raise ValueError("extra statements in hit-test fixture")
    # The inert fixture uses the default body margin in the 800x600 host.
    context = root_box(grid, {}) | dict(hit_x=x - 8, hit_y=y - 8)
    boxes[0].update(float_host=1, children=[boxes[1]])
    yield case(line, "hit", "display:" + grid["display"], expected=str(target + 1),
               context=context, children=[boxes[0], boxes[2]])
