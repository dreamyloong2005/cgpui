"""Offline checks for paired, native rich-text shaping cost samples."""
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.dev import compare_markdown_joining as cli
from scripts.dev.markdown_joining_samples import GROUPS, compare, parse


PHASES = ("cold", "idle", "edit", "undo")
SCRIPTS = ("arabic", "latin")


def output(flags, us=7):
    rows = []
    for script in (reversed(SCRIPTS) if "--latin-first" in flags else SCRIPTS):
        arabic = script == "arabic"
        misses = (11, 0, 10, 0) if arabic else (3, 0, 2, 0)
        for i, phase in enumerate(PHASES):
            lookups = (1923, 962, 1923, 2884)[i]
            rows.append(f"joining.cost script={script} phase={phase} letters=960"
                        f" bytes={3840 if arabic else 2880} runs=960 backend=directwrite glyphs=960"
                        f" lookups={lookups} misses={misses[i]} evictions=0 us={us + i + (0 if arabic else 100)}\r\n")
    return "".join(rows)


def pairs(count):
    def record(flags, us):
        return {"stdout": output(flags, us), "stderr": "", "exit_code": 0}
    return {group: [[record(flags, i), record(flags, 9)] for i in range(count)]
            for group, flags in GROUPS.items()}


class JoiningTests(unittest.TestCase):
    @patch.object(cli.subprocess, "run")
    def test_rotation_and_excluded_work(self, run):
        def launch(args, **_):
            raw = output(args[1:], 500 if run.call_count <= 4 else 10)
            if corrupt and run.call_count == 1:
                raw = raw.replace("lookups=962", "lookups=964")
            return subprocess.CompletedProcess(args, 0, raw.encode(), b"")
        run.side_effect = launch
        with TemporaryDirectory() as folder:
            a, b = (Path(folder) / name for name in ("a", "b"))
            a.write_bytes(b"a")
            b.write_bytes(b"b")
            corrupt = False
            report = cli.collect(a, b, 2)
            self.assertEqual(report["summary"]["arabic-first"]["arabic_cold"]["medians"], [10, 10])
            self.assertEqual([s["launch"] for s in report["schedule"]], ["AB", "BA"])
            self.assertEqual(run.call_count, 12)
            run.reset_mock()
            corrupt = True
            with self.assertRaises(ValueError):
                cli.collect(a, b, 2)

    def test_native_protocol(self):
        self.assertEqual(GROUPS, {"arabic-first": [], "latin-first": ["--latin-first"]})
        for flags in GROUPS.values():
            for backend in ("directwrite", "harfbuzz", "core_text"):
                raw = output(flags).replace("directwrite", backend)
                rows = parse(raw, flags)
                self.assertEqual(rows, parse(raw.replace("\r\n", "\n"), flags))
                self.assertEqual(set(rows), {f"{s}_{p}" for s in SCRIPTS for p in PHASES})
                self.assertEqual(rows["arabic_idle"]["backend"], backend)
                self.assertEqual(rows["arabic_idle"]["lookups"], 962)
                self.assertEqual(rows["latin_undo"]["us"], 110)

    def test_incomplete_reordered_or_wrong_group(self):
        raw = output([])
        lines = raw.splitlines(keepends=True)
        for bad in (raw[:-2], raw + "\n", raw.replace("\r\n", "\r"), raw + raw,
                    "".join(lines[1:]), "".join([lines[1], lines[0], *lines[2:]]),
                    raw.replace("phase=edit", "phase=idle", 1), output(["--latin-first"])):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                parse(bad, [])
        for flags in (["--latin-first"], ["--unknown"], ["--latin-first"] * 2):
            with self.subTest(flags=flags), self.assertRaises(ValueError):
                parse(raw, flags)

    def test_invalid_fields_and_cache_accounting(self):
        raw = output([])
        for old, new in (("letters=960", "letters=959"), ("runs=960", "runs=0"),
                         ("bytes=3840", "bytes=2880"), ("bytes=2880", "bytes=3840"),
                         ("directwrite", "deterministic_fallback"), ("directwrite", "unknown"),
                         ("glyphs=960", "glyphs=0"), ("lookups=1923", "lookups=0"),
                         ("misses=11", "misses=1924"), ("misses=0", "misses=1"),
                         ("evictions=0", "evictions=12"), ("us=7", "us=7 us=7"),
                         ("us=7", "us=-1"), ("us=7", "us=07"), ("us=7", f"us={2**63}"),
                         ("us=7", "ms=7"), ("runs=960 ", "")):
            with self.subTest(new=new), self.assertRaises(ValueError):
                parse(raw.replace(old, new, 1), [])

    def test_per_phase_paired_statistics(self):
        result = compare(pairs(20), 20)
        for group in GROUPS:
            for key, offset in (("arabic_idle", 1), ("latin_edit", 102)):
                row = result[group][key]
                self.assertEqual(row["medians"], [9.5 + offset, 9 + offset])
                self.assertEqual(row["p95"], [18 + offset, 9 + offset])
                self.assertEqual((row["wins"], row["ties"]), (10, 1))

    def test_incomplete_groups_and_counts(self):
        for n in (0, -2, 1, 3):
            with self.subTest(n=n), self.assertRaises(ValueError):
                compare(pairs(n), n)
        data = pairs(2)
        runs = data["arabic-first"]
        for bad in ({}, {"arabic-first": runs}, dict(data, extra=runs), pairs(4),
                    {**data, "latin-first": runs}, {**data, "arabic-first": runs[:-1]},
                    {**data, "arabic-first": [runs[0], runs[1][:1]]}):
            with self.assertRaises(ValueError):
                compare(bad, 2)

    def test_process_failure_or_workload_drift(self):
        data = pairs(2)
        last = data["latin-first"][-1][1]
        raw = last["stdout"]
        for old, new in (("directwrite", "harfbuzz"), ("lookups=962", "lookups=963"),
                         ("misses=3", "misses=2"), ("glyphs=960", "glyphs=961")):
            with self.subTest(new=new), patch.dict(last, stdout=raw.replace(old, new)), self.assertRaises(ValueError):
                compare(data, 2)
        for key, value in (("exit_code", 1), ("exit_code", False), ("stdout", ""), ("stderr", None)):
            with self.subTest(key=key), patch.dict(last, {key: value}), self.assertRaises(ValueError):
                compare(data, 2)


if __name__ == "__main__":
    unittest.main()
