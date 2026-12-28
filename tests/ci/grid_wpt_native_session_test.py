"""A changing worktree may not substitute another build during assessment."""
from hashlib import sha256
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import native_session as host


class AdapterTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.first = self.root / "main" / "cases.txt"
        self.first.parent.mkdir()
        self.second = self.root / "control" / "cases.txt"
        for mock in (patch.object(host, "CACHE", self.root), patch.object(host.subprocess, "run")):
            self.run_process = mock.start()
            self.addCleanup(mock.stop)

    def build(self, command, *, env, **kwargs):
        if len(command) > 1:
            self.assertEqual(command[-1], "grid_wpt_test")
            self.assertEqual(env["CGPUI_GRID_WPT_CAPTURE"], "1")
            path = Path(env["CGPUI_GRID_WPT"]).parent / "grid_wpt_test.exe"
            path.write_bytes(b"adapter image")

    def test_pinned_image_for_subsequent_controls_only(self):
        self.run_process.side_effect = self.build
        with host.adapter(True) as session:
            host.run(self.first)
            host.run(self.second)
            self.assertEqual(session.digest, sha256(b"adapter image").hexdigest())
            self.assertEqual(self.run_process.call_count, 2)
            second = self.run_process.call_args
            self.assertEqual(second.args[0], [str(session.image)])
            self.assertNotIn("CGPUI_GRID_WPT_CAPTURE", second.kwargs["env"])
            self.assertEqual(second.kwargs["env"]["CGPUI_GRID_WPT"], str(self.second))
        self.assertFalse(session.image.exists())
        self.run_process.side_effect = None
        host.run(self.first)
        self.assertNotIn("CGPUI_GRID_WPT_CAPTURE", self.run_process.call_args.kwargs["env"])

    def test_no_rebuild_on_changed_or_missing_image(self):
        self.run_process.side_effect = self.build
        with host.adapter(True) as session:
            host.run(self.first)
            session.image.write_bytes(b"other build")
            with self.assertRaisesRegex(ValueError, "changed"):
                host.run(self.second)
            session.image.unlink()
            with self.assertRaisesRegex(ValueError, "missing"):
                host.run(self.second)
        self.assertEqual(self.run_process.call_count, 1)

    def test_no_old_target_or_empty_image_fallback(self):
        for empty in (False, True):
            with host.adapter(True), self.assertRaisesRegex(ValueError, "missing"):
                if empty:
                    (self.first.parent / "grid_wpt_test.exe").touch()
                host.run(self.first)


@unittest.skipUnless(sys.platform in ("linux", "darwin") and shutil.which("c++"),
                     "requires a native Unix C++ toolchain")
class UnixTransportTest(unittest.TestCase):
    def test_capture_uses_running_binary_not_argv_zero_in_working_directory(self):
        # Compile the transport alone with an echo evaluator so this also
        # exercises the executable permissions of the real filesystem copy.
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            binary = root / "grid_wpt_test"
            shutil.copyfile(host.ROOT / "tests/ui/grid_wpt_transport.hpp", root / "grid_wpt_transport.hpp")
            (root / "grid_wpt_values.hpp").write_text("""
#include <sstream>
namespace grid_wpt {
inline std::string read_request(std::istringstream& s) { std::string v; s >> v; return v; }
inline std::string evaluate(std::string v) { return v; }
inline std::string encode(std::string v) { return v; }
}
""", encoding="ascii")
            subprocess.run(["c++", "-std=c++23", "-x", "c++", "-", "-o", binary], cwd=root, check=True,
                           input=b'''#include "grid_wpt_transport.hpp"
int main(int argc, char** argv) {
  return grid_wpt::run_file(std::getenv("CGPUI_GRID_WPT"), argv[0]);
}
''')

            def launch(data, capture):
                self.assertTrue(capture)
                # PATH launches our test host, but argv[0] is only a basename.
                (data.parent / binary.name).write_bytes(b"stale build in cwd")
                env = dict(os.environ, PATH=str(root), CGPUI_GRID_WPT=str(data), CGPUI_GRID_WPT_CAPTURE="1")
                subprocess.run([binary.name], cwd=data.parent, check=True, env=env)

            with patch.object(host, "CACHE", root), patch.object(host, "_build", launch), host.adapter(True) as s:
                for name in ("main run", "control"):
                    data = root / name / "cases.txt"
                    data.parent.mkdir()
                    data.write_bytes(b"0 probe\n")
                    host.run(data)
                    self.assertEqual(s.digest, sha256(binary.read_bytes()).hexdigest())
                    self.assertEqual((data.parent / "report.txt").read_bytes(), b"0 ok probe\n")
