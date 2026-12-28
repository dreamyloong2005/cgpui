"""Static translations of the two non-literal Grid Lanes shorthand programs.

These are not CSSOM replays. Each helper clears its target before assigning,
so every native request starts with an empty style. Preserve every write in
source order; a shorthand can replace an earlier longhand and vice versa.
"""
from hashlib import sha256

from .definition_sources import Statements
from .parsing_cases import case, standard
from .parsing_fixtures import Fixture
from .parsing_literals import Call, unquote

VALID = "grid-lanes-shorthand-valid.html"
SERIALIZATION = "grid-lanes-shorthand-serialization.html"
DIGESTS = {
    VALID: "db893887d88ff2efa9789dc322bde0305a10318e89eea5117b75fc50efbdee3d",
    SERIALIZATION: "e4fe08be14b1a12405ba950309073eb07e9c8b961deeab04da53e510814b2389",
}
PROP = "grid-lanes"
LONGHANDS = {"gridTemplateRows": "grid-template-rows", "gridTemplateColumns": "grid-template-columns",
             "gridTemplateAreas": "grid-template-areas", "gridLanesDirection": "grid-lanes-direction"}


def _description(script):
    # A backtick description is one inert token, never interpolated here.
    token = script.pop()
    if not (token.startswith("`") and token.endswith("`")):
        raise ValueError("expected the reviewed test description")


def _write(name, value):
    prop = PROP if name == "gridLanes" else LONGHANDS.get(name)
    if not prop or not isinstance(value, str) or not value or any(ch in value for ch in ";!\x1e"):
        raise ValueError("unsupported grid-lanes style write")
    return f"{prop}:{value}"


def _valid(doc, script):
    style = doc.target("div")
    if style.keys() != {PROP} or not style[PROP].endswith(" !important"):
        raise ValueError("missing important shorthand")
    script.expect("test(()=>{")
    line = script.lines[script.pos]
    script.expect("assert_equals(getComputedStyle(div).gridLanes,")
    expected = unquote(script.pop())
    script.expect(");},")
    unquote(script.pop())
    script.expect(");")
    yield case(line, "computed", f"{PROP}:{style[PROP]}", PROP, expected)

    script.expect("""
        function test_valid_grid_lanes_value(property,value,serializedValue) {
          if (arguments.length < 3) serializedValue=value;
          var stringifiedValue=JSON.stringify(value);
          test(()=>{
            var testDiv=document.getElementById('testDiv');
            testDiv.style[property]="";
            testDiv.style[property]=value;
            var readValue=getComputedStyle(testDiv).getPropertyValue(property);
            assert_not_equals(readValue,"","property should be set");
            assert_equals(readValue,serializedValue,"serialization should be canonical");
          },
    """)
    _description(script)
    script.expect(");}")
    while script.pos < len(script.tokens):
        line, helper = script.lines[script.pos], script.pop()
        script.expect("(")
        args = script.sequence(")")
        script.expect(";")
        if len(args) not in (2, 3) or args[0] != PROP:
            raise ValueError("unexpected grid-lanes helper arguments")
        css = _write("gridLanes", args[1])
        expected = args[-1]
        if helper == "test_valid_grid_lanes_value" and isinstance(expected, str) and expected:
            # Exact equality to a non-empty string also enforces assert_not_equals(..., "").
            yield case(line, "computed", css, PROP, expected)
        elif (helper == "test_shorthand_value" and isinstance(expected, dict)
              and expected.keys() == set(LONGHANDS.values())
              and all(isinstance(v, str) and v for v in expected.values())):
            # Four canonical longhands with roundtrips + exact assigned property set.
            yield from standard(doc, Call(line, helper, args))
        else:
            raise ValueError("unsupported grid-lanes shorthand helper")


def _serialization(script):
    script.expect("""
        function testValidGridLanes(gridTemplateRowsValue,gridTemplateColumnsValue,
            gridTemplateAreasValue,gridLanesDirectionValue,serializedGridLanesValue) {
          test(()=>{
            const root=document.documentElement;
            const properties=[
    """)
    for name in LONGHANDS:
        script.expect(f'["{name}",{name}Value],')
    script.expect("""
            ];
            for(const [property,value] of properties) {
              root.style[property]="";
              root.style[property]=value;
            }
            assert_equals(root.style.gridLanes,serializedGridLanesValue);
          },
    """)
    _description(script)
    script.expect("""
          );}
        function test_grid_lanes_serialization(description,setupCallback,expectedValue) {
          test(()=>{
            const testDiv=document.getElementById('testDiv');
    """)
    for name in ("gridLanes", *LONGHANDS):
        script.expect(f'testDiv.style.{name}="";')
    script.expect("""
            setupCallback(testDiv);
            const computedValue=getComputedStyle(testDiv).gridLanes;
            assert_equals(computedValue,expectedValue,
    """)
    _description(script)
    script.expect(");},description);}")
    while script.pos < len(script.tokens):
        line = script.lines[script.pos]
        if script.take("testValidGridLanes"):
            script.expect("(")
            *values, expected = script.sequence(")")
            script.expect(";")
            if not isinstance(expected, str):
                raise ValueError("expected a single specified serialization")
            writes = [_write(k, v) for k, v in zip(LONGHANDS, values, strict=True)]
            yield case(line, "specified", ";".join(writes), PROP, expected)
        else:
            script.expect("test_grid_lanes_serialization(")
            unquote(script.pop())  # Description only, not the assignment source.
            script.expect(",(element)=>{")
            writes = []
            while not script.take("}"):
                script.expect("element.style.")
                name = script.pop()
                script.expect("=")
                writes.append(_write(name, unquote(script.pop())))
                script.expect(";")
            if not writes:
                raise ValueError("no grid-lanes assignments")
            script.expect(",")
            expected = unquote(script.pop())
            script.expect(");")
            yield case(line, "computed", ";".join(writes), PROP, expected)


def cases(path):
    if path.name not in DIGESTS or sha256(path.read_bytes()).hexdigest() != DIGESTS[path.name]:
        raise ValueError("unreviewed grid-lanes shorthand program")
    doc = Fixture(path)
    (line, source), = doc.scripts
    script = Statements(source, line)
    result = list(_valid(doc, script) if path.name == VALID else _serialization(script))
    if not result or script.pos != len(script.tokens):
        raise ValueError("incomplete grid-lanes shorthand translation")
    for row in result:
        row["context"] = {"grid_profile": 1}
    return result
