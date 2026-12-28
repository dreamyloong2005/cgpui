"""The tentative explicit-only CSSOM proposal also asserts child geometry."""
import re

from .definition_sources import Statements
from .parsing_cases import TRACKS, case


def extract(source, make_boxes):
    (line, code), = source.scripts
    if not source.helper or not source.ahem:
        raise ValueError("missing track helper or Ahem")
    script = Statements(code, line)
    script.expect("""
      function testSizeAndPositionOfItems(gridId, expectedItemData) {
        let grid = document.getElementById(gridId);
        assert_equals(grid.childElementCount, expectedItemData.length, "childElementCount");
        let props = ["offsetWidth", "offsetTop", "offsetHeight"];
        for (let i = 0; i < expectedItemData.length; ++i)
          for (let prop of props)
            assert_equals(grid.children[i][prop], expectedItemData[i][prop], "children[" + i + "]." + prop);
      }
      function testGrid(gridId, columnsStyle, rowsStyle, columnsComputedValue, rowsComputedValue, expectedItemData) {
        TestingUtils.testGridTemplateColumnsRows(gridId, columnsStyle, rowsStyle, columnsComputedValue, rowsComputedValue);
        test(function() {
          testSizeAndPositionOfItems(gridId, expectedItemData);
        }, "Children of '" + gridId + "' with: grid-template-columns: " + columnsStyle + "; and grid-template-rows: " + rowsStyle + ";");
      }
      setup({explicit_done:true});
      document.fonts.ready.then(()=>{""")
    while script.take("testGrid"):
        line = script.lines[script.pos - 1]
        script.expect("(")
        target, cols, rows, col_value, row_value, expected = script.sequence(")")
        script.expect(";")
        if source.target(target).get("position") != "relative":
            raise ValueError("expected a positioned offsetParent")
        box = make_boxes(source, target)
        # Every call overwrites both properties with valid track sizes or
        # explicitly clears them. No retained-invalid-value history here.
        box["track_inputs"] = [target, cols, rows]
        css = box.pop("declarations")
        for prop, value in zip(TRACKS, (cols, rows), strict=True):
            if value:
                if not re.fullmatch(r"(?:auto|[0-9]+px)(?: (?:auto|[0-9]+px))*", value):
                    raise ValueError("unexpected tentative track assignment")
                css += ";" + prop + ":" + value
            elif value != "":
                raise ValueError("expected explicit clear")
        # Preserve the tentative expectations verbatim. The non-tentative
        # versions of these tests require implicit tracks to be serialized.
        for prop, value in zip(TRACKS, (col_value, row_value), strict=True):
            if not value:
                raise ValueError("missing tentative track expectation")
            yield case(line, "resolved", css, prop, value, **box)
        # The native geometry reader independently checks exactly one rect
        # per child. This grid has no grandchildren or generated boxes.
        if not isinstance(expected, list) or len(expected) != len(box["children"]) or not expected:
            raise ValueError("childElementCount assertion does not match the fixture")
        checks = []
        # The helper's props loop does not include offsetLeft, although the
        # data objects also contain that unused value.
        props = {"offsetWidth": "width", "offsetTop": "y", "offsetHeight": "height"}
        for i, record in enumerate(expected, 1):
            if not isinstance(record, dict) or record.keys() - {*props, "offsetLeft"}:
                raise ValueError("unexpected item record")
            for prop, key in props.items():
                if type(record[prop]) is not int:
                    raise ValueError("non-integer offset")
                checks.append(dict(index=i, key=key, mode="offset", value=record[prop], line=line))
        yield case(line, "geometry", css, checks=checks, child_count=len(expected), **box)
    script.expect("done();});")
    if script.pos != len(script.tokens):
        raise ValueError("extra statements in tentative fixture")
