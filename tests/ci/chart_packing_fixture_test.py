"""Check single-binary packing comparisons without launching a native application."""
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
from chart_transfer_fixture_test import report
from scripts.dev import compare_chart_packing as packing, compare_chart_transfer as transfer
from scripts.dev.chart_pairs import identity, interleave_modes


def output(mode, backend="vulkan", system="wayland", elapsed=1000):
    text = report(mode, backend, system, elapsed)
    for n in range(1, 25):
        text = text.replace(f"image_commands={n} commands=96 batches=76 draws=96",
                            f"image_commands={n} commands={95 + n} batches=81 draws={95 + n}")
    return text


class PackingTests(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.binary = Path(folder.name) / "probe"
        self.binary.write_bytes(b"fixture")
        self.path = Path(folder.name) / "results.json"
        self.run = self.mock(transfer.subprocess, "check_output")
        self.session = self.mock(transfer, "session")
        self.session.return_value = dict(session="unlocked", remote=False, ac_line=1)
        self.order = ("full", "compact", "full", "compact", "compact", "full")

    def mock(self, obj, name):
        matcher = patch.object(obj, name)
        self.addCleanup(matcher.stop)
        return matcher.start()

    def cli(self):
        args = ["probe", str(self.binary), "vulkan", "wayland", "--pairs", "2", "--output", str(self.path)]
        with patch.object(sys, "argv", args), patch("sys.stderr"), patch("sys.stdout"):
            packing.main()

    def test_real_order_and_summary(self):
        self.run.side_effect = [output(mode, elapsed=t) for mode, t in zip(self.order, (5000, 6000, 100, 90, 70, 200))]
        self.cli()
        data = json.loads(self.path.read_text(encoding="utf-8"))
        self.assertEqual(data["schema"], "cgpui.chart-packing.v1")
        self.assertEqual(data["inputs"], [identity(self.binary)])
        self.assertEqual(data["modes"], ["full", "compact"])
        self.assertEqual([call.args[0] for call in self.run.call_args_list],
                         [[str(self.binary.resolve()), "vulkan", "wayland", mode] for mode in self.order])
        self.assertNotIn("win32_session", data)
        self.session.assert_not_called()
        self.assertEqual(data["summary"], packing.compare(data["pairs"]))
        self.assertEqual(data["summary"]["images"], dict(medians=[51855360, 38891520], median_change=-25, wins=2))
        self.assertEqual(data["summary"]["elapsed_p50_ns"]["medians"], [164, 94])
        self.assertEqual(data["summary"]["present_p99_ns"]["medians"], [20, 20])
        self.assertEqual(data["pairs"][1][1]["frames"][0]["image_commands"], 24)
        with self.assertRaises(SystemExit):
            self.cli()
        self.assertEqual(self.run.call_count, 6)

    def test_cross_mode_work_mismatch_even_if_consistent_between_runs(self):
        text = output("compact")
        swapped = text.replace("glyphs=1\r", "glyphs=X\r", 1).replace("glyphs=2\r", "glyphs=1\r", 1)
        for bad in (swapped.replace("glyphs=X", "glyphs=2"), text.replace("commands=119", "commands=118", 1),
                    text.replace("draws=119", "draws=118", 1), text.replace("Example", "Other"),
                    text.replace("scale=1", "scale=2"), text.replace("1024x422", "1024x423")):
            with self.assertRaises(ValueError):
                self.run.side_effect = [bad if mode == "compact" else output(mode) for mode in self.order]
                packing.collect(self.binary, 2, "vulkan", "wayland")

    def test_work_changes_in_warmups_and_late_samples(self):
        for index in (0, 1, 4, 5):
            reports = [output(mode) for mode in self.order]
            reports[index] = reports[index].replace("batches=76", "batches=80").replace("batches=81", "batches=80")
            self.run.side_effect = reports
            with self.subTest(index=index), self.assertRaises(ValueError):
                packing.collect(self.binary, 2, "vulkan", "wayland")

    def test_win32_checks_before_and_after_every_process(self):
        self.run.side_effect = [output(mode, "dx12", "win32") for mode in self.order]
        result = packing.collect(self.binary, 2, "dx12", "win32")
        self.assertEqual(result["win32_session"], self.session.return_value | dict(samples=12))
        self.session.return_value["session"] = "locked"
        self.run.reset_mock()
        with self.assertRaises(ValueError):
            packing.collect(self.binary, 2, "dx12", "win32")
        self.run.assert_not_called()

    def test_mismatched_identity_or_modes_cannot_publish(self):
        with self.assertRaises(ValueError):
            interleave_modes(self.binary, ("full", "full"), 2, self.run, packing.compare)
        with self.assertRaises(ValueError):
            transfer.collect(self.binary, self.binary, 2, "vulkan", "wayland", "full")
        self.run.assert_not_called()

        def rewrite(command, **kwargs):
            self.binary.write_bytes(b"changed")
            return output(command[-1])

        self.run.side_effect = rewrite
        with self.assertRaises(SystemExit):
            self.cli()
        self.assertEqual(self.run.call_count, 6)
        self.assertFalse(self.path.exists())


if __name__ == "__main__":
    unittest.main()
