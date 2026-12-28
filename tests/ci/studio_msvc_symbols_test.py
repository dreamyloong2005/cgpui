"""Offline PE/MAP address selection and external PDB resolution protocol."""
from hashlib import sha256
from pathlib import Path
from struct import pack_into
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts" / "ci"))
from size_tools import studio_msvc_symbols as symbols


BASE = 0x140000000
LOAD = " Preferred load address is 0000000140000000"
PUBLIC = " Address Publics by Value Rva+Base Lib:Object"
STATIC = " Static symbols"
DOCK = "?paint@DockHost@cgpui@@QEBAXXZ"
PANELS = "?paint@Panels@studio@lab@@UEAAXXZ"
SAMPLES = {"0x1010": "main", "0x1080": DOCK, "0x1140": PANELS}
ROWS = [f" 0001:{r - 4096:08x}  {s}  {BASE+r:016x} f   paint.obj"
        for r, s in zip((0x1010, 0x1080, 0x1140), SAMPLES.values())]
MAP = "\r\n".join([LOAD, PUBLIC, *ROWS, STATIC, ROWS[0], ""]).encode()
ANSWER = "".join(f"{s}\r\n??:0:0\r\n\r\n" for s in SAMPLES.values()).encode()


def image(base=BASE, size=8192):
    data = bytearray(1536)
    data[:2] = b"MZ"
    pack_into("<I", data, 60, 64)
    pack_into("<4sHH", data, 64, b"PE\0\0", 0x8664, 1)
    pack_into("<HHH", data, 84, 240, 0x22, 0x20b)
    pack_into("<Q", data, 88 + 24, base)
    pack_into("<I", data, 88 + 56, size)
    pack_into("<I", data, 88 + 108, 16)
    pack_into("<8sIIII", data, 88 + 240, b".text", 1024, 4096, 1024, 512)
    pack_into("<I", data, 88 + 240 + 36, 0x60000020)
    return bytes(data)


def process(code, out=b"", err=b""):
    return subprocess.CompletedProcess(["offline"], code, out, err)


class SymbolTests(unittest.TestCase):
    def test_public_addresses_are_image_relative_and_not_static(self):
        self.assertEqual(symbols.addresses(image(), MAP, True), SAMPLES)
        self.assertEqual(symbols.addresses(image(), MAP, False), {"0x1010": "main"})
        changed = MAP.replace(b"0000000140001010", b"00000001400010f0", 1)
        self.assertEqual(symbols.addresses(image(), changed, False), {"0x10f0": "main"})
        for bad in (b"MZ", image()[:300], b"XX" + image()[2:], image(BASE + 16), image(size=0x1140)):
            with self.assertRaises(ValueError):
                symbols.addresses(bad, MAP, True)

    def test_map_drift_and_ambiguous_symbols(self):
        for old, new in ((PUBLIC, ""), (STATIC, ""), (PUBLIC, PUBLIC + "\r\n" + PUBLIC), (LOAD, LOAD + "\r\n" + LOAD),
                         (STATIC, STATIC + "\r\ninvalid trailing data"), ("0000000140001080", "140001080"),
                         (PUBLIC + "\r\n" + ROWS[0], ROWS[0] + "\r\n" + PUBLIC),
                         (ROWS[0], ""), (ROWS[1], ROWS[1] + "\r\n" + ROWS[1]),
                         ("main", "mainCRTStartup"), ("@DockHost@", "@DockHosts@"),
                         ("@Panels@studio@", "@Panels@other@"), (" f ", "   "),
                         ("0000000140001080", "0000000140001010"), ("0000000140001140", "0000000140000000")):
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                symbols.addresses(image(), MAP.replace(old.encode(), new.encode(), 1), True)

    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.exe = Path(temp.name) / "lab_studio_probe.exe"
        self.pdb = self.exe.with_suffix(".pdb")
        self.pdb.write_bytes(b"fixture")
        self.missing = process(1, err=self.pdb.name.encode() + b": No such file or directory")
        self.identity = dict(name=self.pdb.name, guid="sample", age=4)
        verify = patch.object(symbols, "verify_pdb", return_value=self.identity)
        self.verify = verify.start()
        self.addCleanup(verify.stop)

    def lookup(self):
        return symbols.lookup("symbolizer", self.exe, image(), MAP, self.pdb)

    @patch.object(symbols.subprocess, "run")
    def test_isolated_missing_then_present_without_source_lines(self, run):
        keys = ("_NT_SYMBOL_PATH", "_NT_ALT_SYMBOL_PATH", "DEBUGINFOD_URLS", "LLVM_SYMBOLIZER_OPTS")

        def launch(args, *, cwd, env, capture_output, timeout, check=False):
            self.assertEqual(args, ["symbolizer", "--relative-address", "--obj=" + self.exe.name,
                                    "--no-demangle", *SAMPLES])
            self.assertTrue(capture_output and 0 < timeout <= 30)
            self.assertTrue(all(env.get(k) == "" for k in keys))
            self.assertNotEqual(cwd, self.exe.parent)
            self.assertEqual((cwd / self.exe.name).read_bytes(), image())
            if run.call_count == 1:
                self.assertFalse((cwd / self.pdb.name).exists())
                return self.missing
            self.assertTrue(check)
            self.assertEqual((cwd / self.pdb.name).read_bytes(), b"fixture")
            return process(0, ANSWER)

        run.side_effect = launch
        with patch.dict(symbols.os.environ, {k: "ignored" for k in keys}):
            result = self.lookup()
        self.verify.assert_called_once_with(image(), b"fixture", self.pdb.name)
        self.assertEqual(run.call_count, 2)
        self.assertEqual(result, dict(self.identity, public_rvas=SAMPLES, missing_rejected=True, source_lines=False,
                                      sha256=sha256(b"fixture").hexdigest(), bytes=7))

    def test_unproven_negative_control_or_inexact_output(self):
        for bad in (process(0, err=self.missing.stderr), process(1, ANSWER, self.missing.stderr),
                    process(1, err=b"other.pdb: no such file or directory"), process(1, err=self.pdb.name.encode())):
            with patch.object(symbols.subprocess, "run", return_value=bad) as run, self.assertRaises(ValueError):
                self.lookup()
            self.assertEqual(run.call_count, 1)
        for bad in (process(0, ANSWER, b"warning"), process(0), process(0, ANSWER + ANSWER),
                    process(0, ANSWER.replace(b"main\r\n", b"mainCRTStartup\r\n")),
                    process(0, ANSWER.replace(b"??:0:0", b"file.cpp:8:4", 1)),
                    process(0, ANSWER.replace(DOCK.encode(), PANELS.encode())),
                    process(0, ANSWER.replace(b"UEAAXXZ", b"UEAAXH@Z"))):
            with patch.object(symbols.subprocess, "run", side_effect=[self.missing, bad]), self.assertRaises(ValueError):
                self.lookup()

    def test_wrong_pdb_stops_before_lookup(self):
        self.verify.side_effect = ValueError("stale PDB")
        with patch.object(symbols.subprocess, "run") as run, self.assertRaisesRegex(ValueError, "stale PDB"):
            self.lookup()
        run.assert_not_called()


if __name__ == "__main__":
    unittest.main()
