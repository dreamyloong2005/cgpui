"""A resource limit is not permission to omit, merge, or reorder a WPT fixture."""
import json
from pathlib import Path
from types import SimpleNamespace
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import cascade, cascade_batches, cascade_browser


def panel(n, count=1):
    return dict(css="", selector="*", check_wrapper=True, lanes=True, number=n,
                nodes=[dict(tag="i", text=str(n), attrs={}, parent=-1) for _ in range(count)])


class CascadeBatches(unittest.TestCase):
    def test_browser_override_precedes_discovery(self):
        self.assertIs(cascade.browser_path, cascade_browser.browser_path)
        # Restoring all of os.environ on Windows drops empty entries in
        # the native environment inherited by later Git subprocesses.
        with patch.object(cascade_browser, "os") as system:
            system.getenv.return_value = "explicit-browser"
            self.assertEqual(cascade.browser_path(), Path("explicit-browser"))
            system.getenv.assert_called_once_with("CGPUI_GRID_BROWSER")

    def test_batch_partition_owns_no_browser_or_layout(self):
        source = Path(cascade_batches.__file__).read_text(encoding="utf-8")
        self.assertLessEqual(len(source.splitlines()), 25)
        for forbidden in ("subprocess", "computed_styles", '"body"', '"selector"', '"lanes"'):
            self.assertNotIn(forbidden, source)
        self.assertIs(cascade.batches, cascade_batches.batches)

    def run_batch(self, command, **kwargs):
        html = self.source.read_text(encoding="utf-8")
        docs, _ = json.JSONDecoder().raw_decode(html.split("const fixtures=", 1)[1])
        self.assertIn("--enable-blink-features=CSSGridLanesLayout", command)
        self.batches.append([d["number"] for d in docs])
        rows = [[{"number": d["number"]} for _ in d["nodes"]] for d in docs]
        if self.corrupt == len(self.batches):
            rows.pop()
        return SimpleNamespace(stdout=b"<body>" + json.dumps(["Ahem", rows]).encode() + b"</body>")

    def execute(self, docs, corrupt=None):
        self.batches = []
        self.corrupt = corrupt
        write = Path.write_text

        def remember(path, *args, **kwargs):
            self.source = path
            return write(path, *args, **kwargs)

        with (patch.object(cascade.subprocess, "run", self.run_batch),
              patch.object(Path, "write_text", remember)):
            return cascade.computed_styles(docs, Path("not-launched"))

    def test_order_and_font_mapping(self):
        docs = [panel(i, count) for i, count in enumerate([2000, 1, 1000, 3300, 1])]
        result = self.execute(docs)
        self.assertEqual(self.batches, [[0, 1], [2], [3], [4]])
        self.assertEqual([r[-1]["number"] for r in result], list(range(5)))
        self.assertTrue(all(n["default_family"] == "Ahem" for d in docs for n in d["nodes"]))

    def test_missing_batch_result_fails_closed(self):
        with self.assertRaises(ValueError):
            self.execute([panel(i) for i in range(600)], corrupt=2)
        self.assertEqual([len(b) for b in self.batches], [256, 256])

    def test_zero_nodes_does_not_skip_a_document(self):
        self.assertEqual(self.execute([panel(0, 0)]), [[]])
        self.assertEqual(self.batches, [[0]])
