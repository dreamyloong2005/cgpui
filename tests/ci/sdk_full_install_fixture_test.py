"""One local prefix, no real compiler, release manifest or native windows."""

from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
from sdk_offscreen_audit_fixture_test import installation, COMBINED
import sdk_full_install as full


class FullInstall(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()

    def test_all_consumers_share_one_relocated_installation(self):
        for platform, expected in (("windows", 32), ("linux", 29)):
            receipt, paths = installation(platform, True, COMBINED)
            base = [{"path": path} for path in paths]
            args = SimpleNamespace(platform=platform, with_tools=True, with_widgets=True,
                                   with_content=True, with_offscreen=True)
            sdk = self.root / "Local SDK"
            compiler = {"path": "fixture"}

            def consume(folder, prefix, opts, graph, tool, jobs, sample, *, standalone=None):
                self.assertEqual((prefix, opts, graph, tool, jobs), (sdk, args, base, compiler, 1))
                self.assertEqual(sample, sdk / "share/cgpui/sdk_consumer" / ("offscreen" if standalone else ""))
                orders = standalone(paths) if standalone else full.link_orders(paths, True, True, True)
                return sorted(full.test_cases(orders)), {name: dict(links=v[0]) for name, v in orders.items()}

            def images(work, prefix, host, layout, archives, links, *, compiler):
                self.assertEqual((prefix, host, links, compiler), (sdk, platform, paths, "fixture"))
                self.assertEqual(archives, paths + [c["library"] for c in receipt["components"].values()])
                self.assertEqual(layout, full.codec_layout(full.ROOT, platform))
                programs = {"sdk_" + k + "_consumer": dict(bytes=1, sha256=k) for k in full.CASES}
                return dict(layout=layout, programs=programs, links=dict.fromkeys(programs, paths),
                            tests=sorted(full.CASES), symbols={"fixture": paths[0]})

            def inspect(folder, name, tool, links):
                return dict(bytes=1, sha256=name[4:-9], links=links)

            with patch.object(full, "consume", side_effect=consume), patch.object(full, "loaded", return_value=[]), \
                    patch.object(full, "consume_images", side_effect=images), patch.object(full, "inspect", inspect):
                result = full.consumers(self.root, sdk, args, base, receipt, compiler, 1)
                self.assertEqual(len(result["programs"]), expected)
                self.assertEqual(len(result["tests"]), expected - 1)
                self.assertIn("sdk_consumer", result["programs"])
                self.assertNotIn("consumer", result["tests"])
                with patch.object(full, "inspect", return_value=dict(bytes=2, sha256="wrong")):
                    with self.assertRaisesRegex(ValueError, "image consumer"):
                        full.consumers(self.root, sdk, args, base, receipt, compiler, 1)
                def duplicate(*a, **kwargs):
                    result = images(*a, **kwargs)
                    result["tests"] += ["gif"]
                    return result

                with patch.object(full, "consume_images", side_effect=duplicate):
                    with self.assertRaisesRegex(ValueError, "matrix"):
                        full.consumers(self.root, sdk, args, base, receipt, compiler, 1)

    def test_reject_stale_artifact_or_header_before_writing_report(self):
        out = self.root / "report"
        sdk = out / "Local SDK"
        sdk.mkdir(parents=True)
        header = sdk / "include/cgpui/a.hpp"
        header.parent.mkdir(parents=True)
        header.write_bytes(b"// header")
        program = self.root / "bin/hello-window/hello_window"
        program.parent.mkdir(parents=True)
        program.write_bytes(b"exe")
        target = sdk / "bin/hello_window"
        target.parent.mkdir()
        target.write_bytes(program.read_bytes())
        receipt = dict(files=full.PACKER.file_entries(sdk))
        original_header = self.root / "include/cgpui/a.hpp"
        original_header.parent.mkdir(parents=True)
        original_header.write_bytes(header.read_bytes())
        args = SimpleNamespace(platform="linux", build_dir=self.root, repo_root=self.root,
                               executable=["hello-window/hello_window"])
        sources = full.artifact_sources(args, [])
        self.assertEqual(sources, {"bin/hello_window": program, "include/cgpui/a.hpp": original_header})
        hashes = full.source_hashes(sources)
        full.check_files(sdk, receipt, hashes)
        for file in (program, target, header, original_header):
            original = file.read_bytes()
            file.write_bytes(b"changed")
            with self.subTest(file=file), self.assertRaises(ValueError):
                full.check_files(sdk, receipt, full.source_hashes(sources))
            file.write_bytes(original)
        program.write_bytes(b"substituted")
        target.write_bytes(program.read_bytes())
        with self.assertRaisesRegex(ValueError, "build input"):
            full.check_files(sdk, dict(files=full.PACKER.file_entries(sdk)), hashes)
        (sdk / "manifest.json").write_bytes(b"{}")
        with self.assertRaisesRegex(ValueError, "Relocated"):
            full.check_files(sdk, dict(files=full.PACKER.file_entries(sdk)), full.source_hashes(sources))

    def test_never_overwrite_or_use_workspace_as_output(self):
        workspace = self.root / "build"
        workspace.mkdir()
        for output in (self.root, workspace / "report", full.ROOT / "report"):
            with self.assertRaises((ValueError, FileExistsError)):
                full.measure(workspace, output, 1)


if __name__ == "__main__":
    unittest.main()
