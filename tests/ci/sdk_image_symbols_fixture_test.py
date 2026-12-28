"""Synthetic COFF, ELF and Mach-O listings; no SDK or native toolchain required."""

from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/ci"))
import sdk_image_symbols as audit


SDK = Path("Relocated SDK")
CL = Path("MSVC tools/cl.exe")
TOOLS = {"windows": [CL.with_name("link.exe"), "/dump", "/nologo", "/linkermember:1"],
         "linux": ["nm", "-g", "--defined-only"], "macos": ["xcrun", "nm", "-gU"]}
FUNCTIONS = ("stbi_load_gif_from_memory", "stbi_load_from_memory", "stbi_image_free",
             "decode_image", "decode_gif", "detect_encoded_image_format")
MSVC = ("?decode_image@cgpui@@YA?AUImageDecodeResult@1@V?$span@$$CBE$0?0@std@@UImageDecodeLimits@1@@Z",
        "?decode_gif@cgpui@@YA?AUGifDecodeResult@1@V?$span@$$CBE$0?0@std@@UGifDecodeLimits@1@@Z",
        "?detect_encoded_image_format@detail@cgpui@@YA?AW4EncodedImageFormat@2@V?$span@$$CBE$0?0@std@@@Z")
ITANIUM = ("_ZN5cgpui12decode_imageESt4spanIKhLm18446744073709551615EENS_17ImageDecodeLimitsE",
           "_ZN5cgpui10decode_gifESt4spanIKhLm18446744073709551615EENS_15GifDecodeLimitsE",
           "_ZN5cgpui6detail27detect_encoded_image_formatESt4spanIKhLm18446744073709551615EE")


class ImageSymbols(unittest.TestCase):
    def layout(self, platform, split=True):
        self.platform = platform
        win = platform == "windows"
        template = "lib/{}.lib" if win else "lib/lib{}.a"
        renderer = template.format("cgpui_renderer")
        self.other = template.format("plutovg")
        owner = template.format("cgpui_image_codec") if split else renderer
        self.expected = dict.fromkeys(FUNCTIONS, owner)
        self.expected["decode_gif"] = renderer
        names = FUNCTIONS[:3] + (MSVC if win else ITANIUM)
        self.names = dict(zip(FUNCTIONS, names, strict=True))
        self.rows = {path: self.row("unrelated") for path in (renderer, owner, self.other)}
        for key, path in self.expected.items():
            self.rows[path] += self.row(self.names[key])

    def row(self, symbol, offset="1A2"):
        if self.platform == "windows":
            return f"    {offset} {symbol}\r\n"
        prefix = "_" if self.platform == "macos" else ""
        return f"member.o:\n0000000000000000 T {prefix}{symbol}\n"

    def check(self):
        seen = []

        def listing(args, *, timeout):
            self.assertEqual(args[:-1], TOOLS[self.platform])
            self.assertGreater(timeout, 0)
            path = args[-1].relative_to(SDK).as_posix()
            seen.append(path)
            return self.rows[path].encode()

        with patch.object(audit.subprocess, "check_output", side_effect=listing):
            result = audit.check_symbols(SDK, list(self.rows), self.platform, str(CL))
        self.assertCountEqual(seen, self.rows.keys())
        self.assertEqual(result, self.expected)

    def test_all_base_archives_in_both_layouts(self):
        for platform in TOOLS:
            for split in (False, True):
                with self.subTest(platform=platform, split=split):
                    self.layout(platform, split)
                    self.rows[self.other] += self.row("stbi_load_from_memory_extra")
                    self.rows[self.other] += self.row("__imp_stbi_image_free")
                    self.rows[self.other] += self.row("?decode_gif@other@@YAXXZ")
                    self.rows[self.other] += self.row("_ZN5other10decode_gifEv")
                    self.rows[self.other] += "                 U stbi_image_free\n"
                    self.check()

    def test_missing_moved_and_duplicate_definitions(self):
        for platform in TOOLS:
            for key in FUNCTIONS:
                for change in ("missing", "moved", "same archive", "other archive"):
                    with self.subTest(platform=platform, symbol=key, change=change):
                        self.layout(platform)
                        owner, symbol = self.expected[key], self.names[key]
                        if change in ("missing", "moved"):
                            self.rows[owner] = self.rows[owner].replace(self.row(symbol), "")
                        if change != "missing":
                            target = owner if change == "same archive" else self.other
                            self.rows[target] += self.row(symbol, "FD0")
                        with self.assertRaisesRegex(ValueError, key):
                            self.check()

    def test_bad_tools_and_incomplete_listings(self):
        for platform in TOOLS:
            self.layout(platform)
            self.rows[self.other] = "Not a symbol listing\n"
            with self.assertRaisesRegex(ValueError, "plutovg"):
                self.check()
        for platform in ("windows", "unknown"):
            with self.assertRaises(ValueError):
                audit.check_symbols(SDK, [], platform)


if __name__ == "__main__":
    unittest.main()
