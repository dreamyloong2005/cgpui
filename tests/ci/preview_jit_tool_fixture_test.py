"""Protocol tests need no LLVM. Opt in separately to executing the installed REPL."""
from io import BytesIO
import os
from pathlib import Path
import shutil
import sys
from threading import Event
import unittest
from unittest.mock import Mock, patch

import preview_jit_tool as jit

DIAGNOSTIC = (b'input_line_3:1:2: error: CGPUI_EXPECTED_JIT_FAILURE\r\n'
              b'    1 | #error CGPUI_EXPECTED_JIT_FAILURE\r\n'
              b'      |  ^\r\nerror: Parsing failed.\r\nH7 001 00\r\n')


class ToolProtocol(unittest.TestCase):
    def child(self, output):
        self.enterContext(patch.object(jit, '_executable', return_value=Path(__file__)))
        self.enterContext(patch.object(jit, '_peak', return_value=48256))
        self.start = self.enterContext(patch.object(jit.subprocess, 'Popen'))
        child = self.start.return_value
        child.stdin, child.stderr = BytesIO(), BytesIO(output)
        child.pid = 72
        child.poll.return_value = None

        def reap(timeout):
            child.poll.return_value = 0
            return 0

        child.wait.side_effect = reap
        self.process = child
        return jit.JitTool(Path(__file__))

    def test_tool_path_is_not_a_command(self):
        with patch.object(jit.subprocess, 'Popen') as start, patch.object(shutil, 'which', return_value=None):
            for arg in ('clang-repl', Path('clang-repl.exe'), Path(__file__).resolve(),
                        Path(__file__).resolve().with_name('clang-repl.exe')):
                with self.assertRaises(ValueError):
                    jit.JitTool(arg)
            start.assert_not_called()

    def test_only_two_steps_one_process_and_real_diagnostic(self):
        prefix = b'In file included from <<< inputs >>>:1:\n'
        first = prefix + DIAGNOSTIC
        second = DIAGNOSTIC.replace(b'line_3', b'line_7').replace(b'001', b'003')
        tool = self.child(first + b'H7 002 50\n' + second + b'H7 004 05\n')
        with tool:
            self.assertEqual(tool.pid, 72)
            for invalid in [0, 25, 51, 5.0, True, None, '5', '50\n%quit', Path('policy.hpp')]:
                with self.assertRaises(ValueError):
                    tool.update(invalid)
            self.assertEqual(self.process.stdin.getvalue(), b'')
            self.assertEqual(tool.diagnostic(), jit.FAILURE)
            self.assertEqual(tool.update(50), 50)
            self.assertEqual(tool.diagnostic(), jit.FAILURE)
            self.assertEqual(tool.update(5), 5)
            commands = self.process.stdin.getvalue()
            self.assertEqual(commands.count(b'void emit('), 1)
            self.assertIn(b'int step_2(){return false ? 5 : 50;}', commands)
            self.assertIn(b'int step_4(){return true ? 5 : 50;}', commands)
            self.assertEqual(tool.peak_bytes, 48256)
        self.start.assert_called_once()
        self.process.kill.assert_not_called()
        self.assertIsNone(tool.pid)
        with self.assertRaises(RuntimeError):
            tool.update(5)
        with self.assertRaises(RuntimeError):
            tool.__enter__()

    def test_stale_wrong_or_truncated_step_closes_the_tool(self):
        for bad in (b'', b'H7 001 05', b'H7 002 05\n', b'H7 001 50\n', b'x'*512 + b'\n',
                    b'error: private\nH7 001 05\n'):
            with self.subTest(bad=bad), self.child(bad) as tool:
                with self.assertRaisesRegex(RuntimeError, '^Invalid JIT response$'):
                    tool.update(5)
                self.assertIsNone(tool.pid)
                self.process.kill.assert_called_once()

    def test_reject_echo_unrelated_error_or_wrong_location(self):
        for bad in (b'H7 001 00\n', DIAGNOSTIC.split(b'\n', 1)[1],
                    DIAGNOSTIC.replace(b'line_3', b'line_1'),
                    DIAGNOSTIC.replace(b'EXPECTED_JIT_FAILURE', b'OTHER', 1),
                    DIAGNOSTIC.replace(b'H7 001 00', b'H7 001 05')):
            with self.subTest(bad=bad), self.child(bad) as tool:
                with self.assertRaises(RuntimeError):
                    tool.diagnostic()
                self.assertIsNone(tool.pid)

    def test_timeout_reaps_the_only_child(self):
        stopped = Event()
        tool = self.child(b'')
        self.process.stderr = Mock()
        self.process.stderr.readline.side_effect = lambda limit: b'' if stopped.wait(3) else b'H7 001 05\n'
        self.process.kill.side_effect = stopped.set
        with patch.object(jit, 'TIMEOUT', .05), tool:
            with self.assertRaises(TimeoutError):
                tool.update(5)
            self.assertTrue(stopped.is_set())
            self.process.wait.assert_called_once()
            self.assertIsNone(tool.pid)

    def test_trailing_data_is_not_a_clean_exit(self):
        with self.assertRaisesRegex(RuntimeError, 'Unclean'), self.child(b'H7 001 05\nlate') as tool:
            self.assertEqual(tool.update(5), 5)


@unittest.skipUnless(sys.platform == 'win32' and os.getenv('CGPUI_TEST_CLANG_REPL') == '1',
                     'Requires explicit Windows CGPUI_TEST_CLANG_REPL=1')
class InstalledTool(unittest.TestCase):
    def test_real_diagnostics_recovery_and_retirement(self):
        path = Path(shutil.which('clang-repl'))
        with jit.JitTool(path) as tool:
            pid = tool.pid
            self.assertGreater(pid, 0)
            self.assertEqual(tool.tool_bytes, path.stat().st_size)
            for step in (50, 5, 5, 50):
                self.assertEqual(tool.update(step), step)
                self.assertEqual(tool.diagnostic(), jit.FAILURE)
                self.assertEqual(tool.update(step), step)
                self.assertEqual(tool.pid, pid)
                self.assertGreater(tool.peak_bytes, 0)
        self.assertIsNone(tool.pid)


if __name__ == '__main__':
    unittest.main()
