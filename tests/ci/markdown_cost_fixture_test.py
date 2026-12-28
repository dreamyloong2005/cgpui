"""Offline protocol checks for the two Markdown model cost probes."""
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.dev.compare_markdown_cost import collect, main
from scripts.dev.markdown_cost_samples import compare, parse


def timings(name, scale):
    raw = ",".join(str(n * scale) for n in reversed(range(30)))
    return f" {name}_ns={raw} {name}_p50_ns={14 * scale} {name}_p95_ns={28 * scale}"


def table(mode="rows", scale=1, blocks=2):
    lines = []
    for n in (10000, 100000):
        for target in (n // 2, n - 1):
            for grow in (0, 1):
                op = (" op=insert" if grow else " op=remove") if mode == "rows" else ""
                lines.append(f"table.cost scope=editor rows={n} row={target} grow={grow}{op}"
                             f" warmup=5 rounds=30 max_parsed={blocks}" + timings("replace", scale) +
                             timings("undo", 2) + " source=restored")
    return "\r\n".join(lines) + "\r\n"


def cursor(mode="cursor"):
    stops = {}
    for name, width in (("cjk", 3), ("indicators", 8)):
        size = (1 << 20) // width * width
        near = size // (8 * width) * width
        stops[name] = (size, near * 7, near)
    for name, width in (("marks", 2), ("joiners", 7)):
        cluster = 1 + (1 << 19) // width * width
        stops[name] = (2 * cluster + 8193, 2 * cluster + 8192, cluster)
    stops["sparse"] = (3 * 16384 + 524290, 3 * 16384, 3 * 4096)
    labels = {"cursor": ("cold", "revisit"), "edits": ("after_insert", "after_undo"),
              "transactions": ("insert", "insert_jump", "undo", "undo_jump"),
              "actions": ("select_left", "select_roundtrip", "select_backspace")}
    values = "".join(timings(label, i) for i, label in enumerate(labels[mode], 1))
    return "".join(f"cursor.cost scope=editor fixture={name} bytes={size} far={far} near={near if mode == 'cursor' else 0}"
                   f" warmup=5 rounds=30{values} source=verified\n"
                   for name, (size, far, near) in stops.items())


class MarkdownCostTests(unittest.TestCase):
    def test_column_transactions(self):
        text = "".join(f"table.cost scope=editor rows={n} row={n // 2} column=1 op={op}"
                       " warmup=5 rounds=30 max_parsed=2" + timings("replace", 1) + timings("undo", 2) +
                       timings("redo", 3) + " source=restored\r\n"
                       for n in (10000, 100000) for op in ("remove", "insert"))
        before = parse(text, "columns")
        after = parse(text.replace(timings("redo", 3), timings("redo", 2)), "columns")
        result = compare([[before, after]] * 2, "columns")
        self.assertEqual(len(result), 4)
        self.assertEqual(result["100000-column-insert"]["redo_p95_ns"]["medians"], [84, 56])
        for old, bad in (("column=1", "column=0"), ("op=remove", "op=insert"),
                         ("redo_p50_ns=42", "redo_p50_ns=41"), (timings("redo", 3), "")):
            with self.subTest(old=old), self.assertRaises(ValueError):
                parse(text.replace(old, bad, 1), "columns")

    def test_modes_and_rounds(self):
        rows = parse(table(), "rows")
        self.assertEqual(len(rows), 8)
        self.assertEqual(rows["100000-last-insert"]["replace_ns"], list(reversed(range(30))))
        self.assertEqual(parse(table("table"), "table")["10000-middle-grow"]["grow"], 1)
        self.assertEqual(parse(cursor(), "cursor")["sparse"]["revisit_p95_ns"], 56)
        self.assertEqual(parse(cursor("edits"), "edits")["cjk"]["after_insert_p50_ns"], 14)
        self.assertEqual(parse(cursor("transactions"), "transactions")["marks"]["undo_jump_p95_ns"], 112)
        self.assertEqual(parse(cursor("actions"), "actions")["indicators"]["select_backspace_p95_ns"], 84)
        for mode, data in (("rows", table("table")), ("table", table()), ("cursor", cursor("edits")),
                           ("edits", cursor()), ("cursor", table()), ("transactions", cursor("edits")),
                           ("edits", cursor("transactions")), ("actions", cursor("transactions"))):
            with self.subTest(mode=mode), self.assertRaises(ValueError):
                parse(data, mode)

    def test_fixed_workloads_and_order(self):
        lines = table().splitlines()
        for invalid in (lines[1:], lines + lines[-1:], lines[::-1], [lines[1], *lines[1:]]):
            with self.assertRaises(ValueError):
                parse("\n".join(invalid), "rows")
        for old, bad in (("rows=10000", "rows=9999"), ("row=5000", "row=4999"), ("op=insert", "op=remove"),
                         ("rounds=30", "rounds=31"), ("warmup=5 rounds=30", "rounds=30 warmup=5"),
                         ("max_parsed=2", "max_parsed=0"), ("grow=1", "grow=1 grow=1"),
                         ("source=restored", "source=verified"), ("source=restored", "source=restored extra=0"),
                         ("fixture=cjk", "fixture=marks"), ("far=917504", "far=917490"),
                         ("far=1056770", "far=532481"), ("far=1056766", "far=532479"),
                         ("near=12288", "near=0"), ("bytes=1056771", "bytes=1056770")):
            mode, text = ("rows", table()) if old in table() else ("cursor", cursor())
            with self.subTest(old=old):
                self.assertIn(old, text)
                with self.assertRaises(ValueError):
                    parse(text.replace(old, bad, 1), mode)

    def test_raw_and_percentiles(self):
        for bad in ("", "29,30,", "-1,", "1.5,", "nan,", "inf,", "9223372036854775808,", "0,"):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                parse(table().replace("29,", bad, 1), "rows")
        for metric in ("after_insert", "after_undo"):
            for rank in (50, 95):
                key = f"{metric}_p{rank}_ns="
                with self.subTest(key=key), self.assertRaises(ValueError):
                    parse(cursor("edits").replace(key, key + "1", 1), "edits")
        # Swap the last two totals: percentiles match, one jump ends before its edit.
        for key, n in (("insert_jump", 2), ("undo_jump", 4), ("select_roundtrip", 2)):
            mode = "actions" if key.startswith("select") else "transactions"
            with self.subTest(key=key), self.assertRaises(ValueError):
                parse(cursor(mode).replace(f",{n},0 {key}_", f",0,{n} {key}_", 1), mode)

    def test_pairing_and_counter_drift(self):
        a, b = parse(table(scale=0), "rows"), parse(table(scale=1, blocks=1), "rows")
        c = parse(table(scale=4), "rows")
        pairs = [[a, b], [c, b]]
        result = compare(pairs, "rows")["100000-last-remove"]["replace_p50_ns"]
        self.assertEqual(result, dict(wins=1, medians=[28, 14], median_change=None))
        for invalid in ([], [[a, b]], [[a], [b, c]], [[a, b], [b, parse(table("table"), "table")]]):
            with self.assertRaises(ValueError):
                compare(invalid, "rows")
        c["10000-last-insert"]["undo_ns"][0] = 0
        with self.assertRaises(ValueError):
            compare(pairs, "rows")

    @patch("scripts.dev.compare_markdown_cost.subprocess.check_output")
    @patch("scripts.dev.compare_markdown_cost.pin")
    def test_flags_launch_order_and_output(self, pin, run):
        with TemporaryDirectory() as folder:
            a, b, out = [Path(folder) / name for name in ("a", "b", "out.json")]
            a.write_bytes(b"a")
            b.write_bytes(b"b")
            run.side_effect = [table(scale=x) for x in (90, 80, 1, 2, 3, 4)]
            argv = ["probe", str(a), str(b), "rows", "--pairs", "2", "--cpu", "6", "--output", str(out)]
            with patch.object(sys, "argv", argv), patch("builtins.print"):
                main()
                with patch.object(sys, "stderr"), self.assertRaises(SystemExit) as error:
                    main()
                self.assertEqual(error.exception.code, 2)
            pin.assert_called_once_with(6)
            report = json.loads(out.read_text(encoding="utf-8"))
            self.assertEqual((report["schema"], report["mode"]), ("cgpui.markdown-cost.v1", "rows"))
            self.assertEqual(compare(report["pairs"], "rows"), report["summary"])
            self.assertEqual(report["summary"]["10000-middle-insert"]["replace_p50_ns"]["medians"], [35, 35])
            self.assertEqual([call.args[0] for call in run.call_args_list],
                             [[str(binary.resolve()), "--rows"] for binary in (a, b, a, b, b, a)])
            for mode in ("edits", "transactions", "actions"):
                run.side_effect = [cursor(mode)] * 6
                collect(a, b, mode, 2)
                self.assertEqual(run.call_args.args[0][1:], ["--" + mode])


if __name__ == "__main__":
    unittest.main()
