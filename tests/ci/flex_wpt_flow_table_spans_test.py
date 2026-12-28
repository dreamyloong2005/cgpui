"""Spanning cells keep their real row hierarchy, contents and clips."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import flow_table_spans, flow_table_spans_input as inputs, flows, protocol


def styles(panel):
    result = []
    for n in panel["nodes"]:
        d = {"table": dict(display="table", width="160px", wrapper=[{}, {}]),
             "tr": {"display": "table-row", "vertical-align": "middle"},
             "td": {"display": "table-cell", "vertical-align": "middle", "overflow-x": "hidden",
                    "overflow-y": "hidden", "background-color": "rgb(0, 0, 255)"},
             "div": {"height": "24px", "background-color": "rgb(255, 255, 255)"},
             "p": {"width": "64px"}}[n["tag"]]
        if n["tag"] == "div" and n.get("offsets"):
            d.update(display="flex", width="80px")
        if n["tag"] == "p":
            n["default_family"] = "Arial"
        result.append(d)
    return result


class SpanningCells(unittest.TestCase):
    def test_bad_span_or_colspan_rejected(self):
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / "source.html"
            for attr in ['rowspan="0"', 'rowspan="2" rowspan="3"', 'colspan="2"', 'rowspan="257"']:
                path.write_text(f"<table><tr><td {attr}></td></tr></table>", encoding="utf-8")
                with self.assertRaises(ValueError):
                    inputs.SpanningSource(path, path.parent)

    def test_only_subject_transported_and_centering_observed(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp) / "css/css-flexbox"
            root.mkdir(parents=True)
            path = root / "flexbox_rowspan.html"
            ref = "flexbox_rowspan-ref.html"
            doc = ('<style>table { border-spacing: 0; table-layout: fixed }</style>'
                   '<table><tr><td rowspan="2"><div></div></td><td><div></div></td></tr>'
                   '<tr><td><div></div></td></tr></table>')
            (root / ref).write_text(doc, encoding="utf-8")
            path.write_text(f'<link rel="match" href="{ref}">' + doc.replace("</div>", "<p>&nbsp;</p></div>"),
                            encoding="utf-8")
            row = dict(references=[["/css/css-flexbox/" + ref, "=="]], variants=[dict(metadata={})])
            with patch.object(flow_table_spans.cascade, "computed_styles", lambda docs, _: list(map(styles, docs))):
                case, = flow_table_spans.collect(path, row, None)
        command, = protocol.requests(case)
        for token in ["rowspan 2", "table_spans 1", "text_nbsp 1"]:
            self.assertIn(token, command)
        outer = [0, 0, 160, 48]
        cell = [80, 0, 80, 24]
        bottom = [80, 24, 80, 24]
        frames = [outer, outer, [0, 0, 160, 24], [0, 0, 80, 48], [0, 12, 80, 24], [0, 12, 64, 24],
                  cell, cell, cell, [0, 24, 160, 24], bottom, bottom, bottom]
        self.assertEqual(flows.compare(case, [frames])["status"], "passed")
        frames[4][1] += 1
        self.assertEqual(flows.compare(case, [frames])["differing_pixels"], 160)
        case["expected"] = []
        self.assertEqual(protocol.requests(case), [command])
