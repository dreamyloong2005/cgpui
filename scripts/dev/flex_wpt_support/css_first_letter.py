"""Read the CSSOM pseudo-element query without creating a layout subject."""
from grid_wpt_support.layout_phases import Stages
from grid_wpt_support.parsing_literals import unquote
from .css_records import declaration, query


def first_letter(fixture, line, source):
    s = Stages([source], [])
    s.expect("""test(function(){
        let order = getComputedStyle(document.querySelector('div'), '::first-letter').order;
        assert_not_equals(order,""")
    value = unquote(s.pop())
    s.expect(");});")
    node, = fixture.stack[0].children
    selectors = ("div", "div::first-letter")
    if (s.pos != len(s.tokens) or set(fixture.rules) != set(selectors) or node.attrs or
            not node.text.strip() or node.children):
        raise ValueError("extra first-letter rules, markup or assertions")
    styles = [declaration(fixture.rules[k]) for k in selectors]
    yield dict(query(line, "first_letter", "order", styles, value), negate=True)
