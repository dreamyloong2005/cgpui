"""Native transfer protocol checks without launching a graphical application."""
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from scripts.dev.chart_transfer_samples import parse
from scripts.dev.compare_chart_transfer import collect, main


def report(mode="full", backend="vulkan", system="wayland", elapsed=1000, atlas=3 * 1024 * 422):
    history = mode.startswith("history")
    points = 1143360 if history or mode in ("full", "compact") else 1000000
    payload = 0 if mode in ("idle", "history") else atlas if mode == "compact" else 1728512
    metal = backend == "metal"
    lines = [f"charts.transfer mode={mode} system={system} backend={backend} software=1 scale=1 "
             f"plot=1024x422 points={points} visible={250000 if history else points} warmup=5 rounds=30 "
             "clock=cpu_wall endpoint=after_frame gpu_time=0 physical_input=0 adapter=Example GPU (64 bits)"]
    extra = "" if metal else " pacing_ns=1 prep_ns=2 present_ns=20"
    for i in range(30):
        commands = f"image_commands={24 - i % 24} " if mode == "compact" else ""
        lines.append(f"charts.frame i={i} elapsed_ns={elapsed + i} update_ns=0 build_ns=100 layout_ns=3 "
                     f"paint_ns=4 submit_ns=50 renderer_ns=40 acquire_ns=1 record_ns=7 queue_ns=5{extra} "
                     f"{commands}commands=96 batches=76 draws=96 requested={payload} images={payload} glyphs={i}")
    totals = f"charts.summary images={30 * payload} glyphs=435"
    phases = [("elapsed", elapsed), ("build", 100), ("submit", 50), ("renderer", 40)]
    for name, value in phases + ([] if metal else [("present", 20)]):
        for rank, index in ((50, 14), (95, 28), (99, 29)):
            totals += f" {name}_p{rank}_ns={value + (index if name == 'elapsed' else 0)}"
    lines.append(totals + " checks=ok")
    return "\r\n".join(lines) + "\r\n"


class TransferTests(unittest.TestCase):
    def test_modes_and_raw_timings(self):
        for mode in ("idle", "replay", "history", "history_replay", "full", "compact"):
            sample = parse(report(mode), "vulkan", "wayland", mode)
            self.assertEqual(sample["header"]["adapter"], "Example GPU (64 bits)")
            self.assertEqual(sample["frames"][29]["glyphs"], 29)
            self.assertEqual([sample["summary"][f"elapsed_p{q}_ns"] for q in (50, 95, 99)], [1014, 1028, 1029])

    def test_compact_limits(self):
        for bad in (0, 513, 1296384 + 512, 1728512):
            with self.subTest(atlas=bad), self.assertRaises(ValueError):
                parse(report("compact", atlas=bad), "vulkan", "wayland", "compact")
        self.reject_changes((("image_commands=24", ""), ("image_commands=24", "image_commands=0"),
                             ("image_commands=24", "image_commands=25"), ("commands=96", "commands=23"),
                             ("requested=1296384", "requested=512"), ("points=1143360", "points=1000000")), "compact")

    def test_metal_does_not_report_unobserved_stages(self):
        text = report(backend="metal", system="cocoa")
        sample = parse(text, "metal", "cocoa", "full")
        self.assertNotIn("present_p50_ns", sample["summary"])
        for name in ("pacing_ns", "prep_ns", "present_ns"):
            self.assertNotIn(name, sample["frames"][0])
            with self.assertRaises(ValueError):
                parse(text.replace(" queue_ns", f" {name}=0 queue_ns"), "metal", "cocoa", "full")

    def test_header_and_scope(self):
        self.reject_changes((
            ("mode=full", "mode=replay"), ("wayland", "x11"), ("vulkan", "dx12"),
            ("software=1", "software=2"), ("scale=1", "scale=nan"), ("scale=1", "scale=0"),
            ("1024x422", "1024x420"), ("points=1143360", "points=1000000"),
            ("visible=1143360", "visible=250000"), ("warmup=5", "warmup=0"),
            ("rounds=30", "rounds=31"), ("cpu_wall", "gpu"), ("after_frame", "present"),
            ("gpu_time=0", "gpu_time=1"), ("physical_input=0", "physical_input=1"),
            ("Example GPU (64 bits)", ""), ("Example", "Other adapter=Example"),
        ))

    def test_frames_and_summary_must_agree(self):
        self.reject_changes((
            ("commands=96", "commands=96 image_commands=1"),
            ("i=0", "i=1"), ("i=29", "i=28"), ("elapsed_ns=1000", "elapsed_ns=nan"),
            ("queue_ns=5", ""), ("build_ns=100", "build_ns=100 build_ns=100"),
            ("prep_ns=2", "prep_ns=-1"), ("update_ns=0", "update_ns=1001"),
            ("commands=96", "commands=0"), ("draws=96", "draws=18446744073709551616"),
            ("requested=1728512", "requested=0"), ("images=1728512", "images=1"),
            ("images=51855360", "images=0"), ("glyphs=435", "glyphs=434"),
            ("elapsed_p50_ns=1014", "elapsed_p50_ns=1015"), ("renderer_p99_ns=40", ""),
            ("checks=ok", "checks=fail"), ("checks=ok", "checks=ok checks=ok"),
        ))
        text = report()
        for broken in (text + text, text.split("\n", 1)[1], text.rsplit("\n", 2)[0]):
            with self.assertRaises(ValueError):
                parse(broken, "vulkan", "wayland", "full")

    def reject_changes(self, changes, mode="full"):
        text = report(mode)
        for old, bad in changes:
            self.assertIn(old, text)
            with self.subTest(old=old, bad=bad), self.assertRaises(ValueError):
                parse(text.replace(old, bad, 1), "vulkan", "wayland", mode)

    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.a, self.b = [Path(folder.name) / name for name in ("before", "after")]
        self.a.write_bytes(b"a")
        self.b.write_bytes(b"b")

    @patch("scripts.dev.compare_chart_transfer.subprocess.check_output")
    def test_interleaving_and_percentiles(self, run):
        run.side_effect = [report(elapsed=n) for n in (9000, 8000, 1000, 700, 400, 2000)]
        result = collect(self.a, self.b, 2, "vulkan", "wayland", "full")
        self.assertEqual([Path(call.args[0][0]).name for call in run.call_args_list],
                         ["before", "after", "before", "after", "after", "before"])
        for call in run.call_args_list:
            self.assertEqual(call.args[0][1:], ["vulkan", "wayland", "full"])
            self.assertEqual(call.kwargs["env"]["CGPUI_RENDERER"], "vulkan")
            self.assertEqual(call.kwargs["env"]["CGPUI_LINUX_BACKEND"], "wayland")
        self.assertEqual(len(result["pairs"]), 2)
        self.assertEqual(result["pairs"][1][0]["frames"][0]["elapsed_ns"], 2000)
        metric = result["summary"]["elapsed_p50_ns"]
        self.assertEqual(metric["medians"], [1514, 564])
        self.assertEqual(metric["wins"], 2)
        self.assertAlmostEqual(metric["median_change"], ((714 / 1014) + (414 / 2014) - 2) * 50)
        self.assertIsNone(result["summary"]["update_p95_ns"]["median_change"])

    @patch("scripts.dev.compare_chart_transfer.subprocess.check_output")
    def test_no_cross_device_or_different_work(self, run):
        for old, bad in (("Example", "Another"), ("scale=1", "scale=1.5"), ("software=1", "software=0"),
                         ("commands=96", "commands=95"), ("batches=76", "batches=75")):
            with self.subTest(old=old), self.assertRaises(ValueError):
                run.side_effect = [report().replace(old, bad, 1)] + [report()] * 5
                collect(self.a, self.b, 2, "vulkan", "wayland", "full")
        for mode, old, bad in (("full", "draws=96", "draws=95"), ("compact", "image_commands=24", "image_commands=1")):
            with self.assertRaises(ValueError):
                run.side_effect = [report(mode)] * 5 + [report(mode).replace(old, bad, 1)]
                collect(self.a, self.b, 2, "vulkan", "wayland", mode)

    @patch("scripts.dev.compare_chart_transfer.subprocess.check_output")
    def test_reject_unbalanced_or_identical_inputs_before_launch(self, run):
        for candidate, count, system in ((self.b, 0, "win32"), (self.b, 1, "win32"), (self.b, -2, "win32"),
                                         (self.b, 2, "wayland"), (self.a, 2, "win32")):
            with self.assertRaises(ValueError):
                collect(self.a, candidate, count, "dx12", system, "full")
        run.assert_not_called()

    @patch("scripts.dev.compare_chart_transfer.subprocess.check_output")
    def test_no_output_on_failure_or_overwriting_previous_report(self, run):
        path = self.a.parent / "report.json"
        argv = ["probe", str(self.a), str(self.b), "vulkan", "wayland", "full", "--pairs", "2", "--output", str(path)]
        with patch.object(sys, "argv", argv), patch("sys.stderr"), patch("sys.stdout"):
            run.side_effect = subprocess.TimeoutExpired("probe", 60)
            with self.assertRaises(SystemExit):
                main()
            self.assertFalse(path.exists())
            run.side_effect = [report()] * 6
            main()
            data = path.read_bytes()
            self.assertFalse(json.loads(data)["gpu_time_measured"])
            self.assertEqual(len(json.loads(data)["pairs"]), 2)
            with self.assertRaises(SystemExit):
                main()
            self.assertEqual(run.call_count, 7)
            self.assertEqual(path.read_bytes(), data)


if __name__ == "__main__":
    unittest.main()
