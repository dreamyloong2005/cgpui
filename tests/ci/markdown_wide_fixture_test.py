"""Offline protocol, rotation and summary checks for the wide Markdown probe."""
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.dev import compare_markdown_wide as cli
from scripts.dev.markdown_wide_samples import GROUPS, compare, parse


def output(flags, us):
    table = int("--table-first" in flags)
    prime = f"wide.prime us={us}\r\n" if "--prime-cjk" in flags else ""
    return prime + "".join(
        f"wide.line table={t} input={32798 if t else 32781} longest=3840"
        f" cold_us={us} idle_us=0 splice_us=1 edit_draw_us={us + t}\r\n"
        for t in (table, 1 - table))


def record(flags, us):
    text = output(flags, us).replace("splice_us=1 ", f"splice_us={20 - us} ")
    return dict(parse(text, flags), stdout=text, stderr="", exit_code=0)


class WideTests(unittest.TestCase):
    def test_protocol(self):
        flags = ["--table-first", "--prime-cjk"]
        raw = output(flags, 7)
        self.assertEqual(parse(raw, flags)["second"]["edit_draw_us"], 7)
        self.assertEqual(parse(raw.replace("\r\n", "\n"), flags)["prime_us"], 7)
        for bad in (raw[:-2], raw + "\n", raw + raw, raw.replace("\r\n", "\r"), raw.split("\n", 1)[1],
                    raw.replace("table=1", "table=0"), raw.replace("32798", "32781"), raw.replace("3840", "3839"),
                    raw.replace("idle_us=0", "idle_us=0 idle_us=0"), raw.replace("cold_us", "warm_us"),
                    raw.replace("us=7", "us=07"), raw.replace("us=7", "us=-1"), raw.replace("us=7", f"us={2**63}")):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                parse(bad, flags)
        for wrong in ([], ["--prime-cjk"], ["--unknown"]):
            with self.assertRaises(ValueError):
                parse(raw, wrong)

    def test_recompute_and_reject_drift(self):
        pairs = {g: [[record(f, n), record(f, 9)] for n in range(20)] for g, f in GROUPS.items()}
        report = compare(pairs)
        self.assertEqual(report["table-first-prime"]["prime_us"],
                         dict(medians=[9.5, 9], p95=[18, 9], wins=10, ties=1, median_change=None))
        self.assertNotIn("prime_us", report["list-first"])
        self.assertNotIn("first_edit_total_us", report["list-first"])
        totals = compare(pairs, schema="cgpui.wide-line.v2")["list-first"]
        self.assertEqual(totals["first_edit_total_us"]["p95"], [20, 20])  # not P95(20-n) + P95(n) = 37
        self.assertEqual(totals["second_edit_total_us"]["p95"], [21, 21])
        with self.assertRaises(ValueError):
            compare(pairs, 30)
        runs = pairs["list-first"]
        for bad in ({}, dict(pairs, extra=runs), {g: runs[:1] for g in GROUPS},
                    {g: [] for g in GROUPS}, {**pairs, "list-first": runs[:-2]},
                    {**pairs, "list-first": [runs[0][:1], *runs[1:]]}):
            with self.assertRaises(ValueError):
                compare(bad)
        for key, value in (("exit_code", 1), ("exit_code", False), ("stdout", output([], 42)), ("prime_us", 4),
                           ("first", dict(runs[0][0]["first"], cold_us=False)),
                           ("first", dict(runs[0][0]["first"], cold_us=1))):
            with patch.dict(runs[0][0], {key: value}), self.assertRaises(ValueError):
                compare(pairs)

    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.a, self.b, self.out = [Path(folder.name) / name for name in ("a", "b", "out.json")]
        self.a.write_bytes(b"a")
        self.b.write_bytes(b"b")

    @patch.object(cli, "pin")
    @patch.object(cli.subprocess, "run")
    def test_rotation_cli(self, run, pin):
        def launch(args, **_):
            us = 300 if run.call_count <= 8 else (12 if Path(args[0]).name == "a" else 6)
            return subprocess.CompletedProcess(args, 0, output(args[1:], us).encode(), b"")
        run.side_effect = launch
        args = [str(self.a), str(self.b), "--cpu", "6", "--pairs", "4", "--output", str(self.out)]
        with patch("builtins.print"):
            cli.main(args)
        pin.assert_called_once_with(6)
        report = json.loads(self.out.read_text(encoding="utf-8"))
        self.assertEqual(report["rounds"], 4)
        self.assertEqual(report["p95_method"], "nearest-rank")
        self.assertEqual([r["launch"] for r in report["schedule"]], ["AB", "BA", "AB", "BA"])
        self.assertEqual(report["schema"], "cgpui.wide-line.v2")
        self.assertEqual(compare(report["pairs"], schema=report["schema"]), report["summary"])
        self.assertEqual(report["summary"]["list-first"]["first_cold_us"]["median_change"], -50)
        self.assertEqual(report["warmup_excluded"]["list-first"][0]["first"]["cold_us"], 300)
        groups = ["list-first", "table-first", "list-first-prime", "table-first-prime"]
        expected = []
        for i in (0, 0, 1, 2, 3):  # first pass is excluded
            order = groups[i:] + groups[:i]
            for g in order:
                for name in ("ba" if i % 2 else "ab"):
                    expected.append([name, *GROUPS[g]])
        self.assertEqual([[Path(c.args[0][0]).name, *c.args[0][1:]] for c in run.call_args_list], expected)
        with patch("sys.stderr"), self.assertRaises(SystemExit):
            cli.main(args)
        self.assertEqual(run.call_count, 40)

    @patch.object(cli.subprocess, "run")
    def test_input_identity_exit_and_count(self, run):
        for count in (0, -2, 1):
            with self.assertRaises(ValueError):
                cli.collect(self.a, self.b, count)
        self.b.write_bytes(b"a")
        with self.assertRaises(ValueError):
            cli.collect(self.a, self.b, 2)
        run.assert_not_called()
        self.b.write_bytes(b"b")
        run.return_value = subprocess.CompletedProcess([], 3, output([], 1).encode(), b"error")
        with self.assertRaises(subprocess.CalledProcessError):
            cli.collect(self.a, self.b, 2)

        def change(args, **_):
            self.b.write_bytes(b"c")
            return subprocess.CompletedProcess(args, 0, output(args[1:], 1).encode(), b"")
        run.side_effect = change
        with self.assertRaisesRegex(ValueError, "changed"):
            cli.collect(self.a, self.b, 2)


if __name__ == "__main__":
    unittest.main()
