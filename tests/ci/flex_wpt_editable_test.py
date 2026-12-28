"""Do not turn an authored reference dimension into a flex size."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import flow_editable, flows, protocol

TEST = """<link rel=match href="case-ref.html"><link rel=stylesheet href="/fonts/ahem.css">
<style>#target {display:flex;writing-mode:vertical-lr;height:80px;font:15px/1 Ahem;
padding:0;margin:0;border:0;outline:0;background:green}</style>
<p>Rectangle</p><div id="target" contenteditable></div>"""
REF = """<style>div {width:15px;height:80px;margin:0;background:green}</style>
<p>Rectangle</p><div></div>"""


class EditableTests(unittest.TestCase):
    def test_line_and_reference_are_independent(self):
        with TemporaryDirectory() as temp:
            path = Path(temp) / "css" / "css-flexbox" / "case.html"
            path.parent.mkdir(parents=True)
            path.write_text(TEST)
            ref = path.with_name("case-ref.html")
            ref.write_text(REF)
            row = dict(urls=["/css/css-flexbox/case.html"], references=[["/css/css-flexbox/case-ref.html", "=="]],
                       variants=[dict(metadata={})])
            case = flow_editable.collect(path, row)
            self.assertEqual(case["boxes"][0]["editable_line"], 15)
            self.assertNotIn("width", case["boxes"][0])
            actual = [[[0, 0, 15, 80]]]
            self.assertEqual(flows.compare(case, actual)["status"], "passed")
            ref.write_text(REF.replace("15px", "19px"))
            changed = flow_editable.collect(path, row)
            self.assertEqual(protocol.requests(case), protocol.requests(changed))
            self.assertEqual(flows.compare(changed, actual)["status"], "failed")
            path.write_text(TEST.replace("contenteditable", ""))
            with self.assertRaises(ValueError):
                flow_editable.collect(path, row)
