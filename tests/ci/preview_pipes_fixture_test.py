"""Use only our own Python child; no preview app, renderer or display needed."""
import os
from pathlib import Path
import sys
from threading import Event, Thread
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import preview_pipes as pipes

STUB = r"""
import os, sys, time
assert sys.argv[1] == '--pipes'
a, b = map(int, sys.argv[2:4])
assert sys.argv[4:] in ([], ['--allow-capture'])
if os.name == 'nt':
    import msvcrt
    a = msvcrt.open_osfhandle(a, os.O_BINARY | os.O_RDONLY)
    b = msvcrt.open_osfhandle(b, os.O_BINARY | os.O_WRONLY)
else:
    assert a > 2 and b > 2
bad = {b'oversize': b'error 16777217\n', b'negative': b'error -1\n', b'plus': b'error +1\n',
       b'bad': b'private \xff 0\n', b'field': b'private\n', b'partial': b'private 5\nxx',
       b'long': b'a'*2046 + b' 0\n', b'cut': b'private 0', b'crlf': b'private 0\r\n'}
with os.fdopen(a, 'rb') as incoming, os.fdopen(b, 'wb') as outgoing:
    for request in incoming:
        assert request.endswith(b'\n')
        command = request[:-1]
        if command in bad:
            outgoing.write(bad[command])
            break
        if command == b'wait':
            time.sleep(60)
        if command == b'fail':
            outgoing.write(b'ok 0\n')
            sys.exit(7)
        if command == b'trailing':
            outgoing.write(b'ok 0\nunrequested 0\n')
            break
        if command == b'binary':
            assert sys.argv[4:] == ['--allow-capture']
            outgoing.write(b'pixels 131072\n' + bytes(range(256))*512)
        elif command == b'limit':
            outgoing.write(b'a'*2045 + b' 0\n')
        elif command == b'teardown':
            outgoing.write(b'ok 0\n')
            outgoing.flush()
            assert incoming.read() == b''
            outgoing.close()
            time.sleep(60)
        elif command == b'hold':
            outgoing.write(b'ok 0\n')
            outgoing.flush()
            time.sleep(60)
        else:
            outgoing.write(b'size ' + str(len(command)).encode() + b' 0\n')
        outgoing.flush()
"""


def session(capture=False):
    return pipes.Child([sys.executable, '-I', '-B', '-c', STUB], cwd=Path.cwd(), env=dict(os.environ),
                       capture=capture)


class PreviewPipesTests(unittest.TestCase):
    def test_multiple_requests_binary_boundaries_and_disconnect(self):
        with session(True) as child:
            self.assertGreater(child.pid, 0)
            self.assertEqual(child.exchange('x'*512, 5), ('size 512 0', b''))
            self.assertEqual(child.exchange('binary', 5), ('pixels 131072', bytes(range(256))*512))
            self.assertEqual(child.exchange('limit', 5), ('a'*2045 + ' 0', b''))
            child.finish()
            self.assertIsNone(child.pid)
            with self.assertRaises(RuntimeError):
                child.exchange('late', 1)

    def test_invalid_requests_never_reach_the_child(self):
        with session() as child:
            for command in ['x'*513, 'a\nb', 'a\rb', '\u00e9', 'a\tb', 'a\x7fb', '\0']:
                with self.subTest(command=command), self.assertRaises(ValueError):
                    child.exchange(command, 1)
            for timeout in (0, -1, float('nan'), float('inf')):
                with self.assertRaises(ValueError):
                    child.exchange('wait', timeout)
            self.assertEqual(child.exchange('ok', 5), ('size 2 0', b''))
            child.finish()

    def test_malformed_or_truncated_response_permanently_closes_transport(self):
        for command in ['negative', 'oversize', 'plus', 'bad', 'field', 'partial', 'long', 'cut', 'crlf']:
            with self.subTest(command=command), session() as child:
                with self.assertRaises(RuntimeError) as error:
                    child.exchange(command, 5)
                self.assertNotIn('private', str(error.exception))
                with self.assertRaises(RuntimeError):
                    child.exchange('late', 1)

    def test_silent_peer_is_reaped_on_timeout(self):
        with session() as child:
            child.exchange('ready', 5)
            with self.assertRaises(TimeoutError):
                child.exchange('wait', .1)
            with self.assertRaises(RuntimeError):
                child.exchange('late', 1)

    def test_finish_requires_success_and_has_its_own_timeout(self):
        with session() as child:
            child.exchange('hold', 5)
            with self.assertRaisesRegex(TimeoutError, 'control pipe'):
                child.finish(timeout=.1)
        with session() as child:
            child.exchange('teardown', 5)
            process = child._process
            with self.assertRaisesRegex(TimeoutError, 'native teardown'):
                child.finish(timeout=.5)
            self.assertIsNotNone(process.returncode)
        with session() as child:
            self.assertEqual(child.exchange('fail', 5), ('ok 0', b''))
            with self.assertRaises(RuntimeError):
                child.finish()
        with session() as child:
            self.assertEqual(child.exchange('trailing', 5), ('ok 0', b''))
            with self.assertRaises(RuntimeError):
                child.finish()

    def test_late_success_is_not_timely_shutdown(self):
        for eof, exit_time, expected in [(1.01, 1.05, 'control pipe'), (.5, 5.01, 'native teardown')]:
            with session() as child:
                child.exchange('ready', 5)
                with patch.object(pipes, 'monotonic', side_effect=[0, eof, exit_time]):
                    with self.assertRaisesRegex(TimeoutError, expected):
                        child.finish()

    def test_only_one_request_in_flight(self):
        entered, release = Event(), Event()
        original = pipes._transaction
        result = []

        def pause(*args):
            entered.set()
            release.wait(5)
            return original(*args)

        with session() as child, patch.object(pipes, '_transaction', side_effect=pause):
            thread = Thread(target=lambda: result.append(child.exchange('first', 10)))
            thread.start()
            try:
                self.assertTrue(entered.wait(5))
                with self.assertRaises(RuntimeError):
                    child.exchange('second', 1)
            finally:
                release.set()
                thread.join(10)
            self.assertEqual(result, [('size 5 0', b'')])
            child.finish()

    def test_failed_spawn_leaves_no_open_pipe_ends(self):
        ends = []
        create = os.pipe

        def remember():
            pair = create()
            ends.extend(pair)
            return pair

        with patch.object(os, 'pipe', remember), patch.object(pipes.subprocess, 'Popen', side_effect=OSError) as spawn:
            with self.assertRaises(OSError), session():
                self.fail('unexpected child')
        args, options = spawn.call_args
        self.assertEqual(args[0][-3], '--pipes')
        self.assertTrue(options['close_fds'])
        for stream in ['stdin', 'stdout', 'stderr']:
            self.assertEqual(options[stream], pipes.subprocess.DEVNULL)
        inherited = (options['startupinfo'].lpAttributeList['handle_list'] if os.name == 'nt'
                     else options['pass_fds'])
        self.assertEqual(list(inherited), list(map(int, args[0][-2:])))
        self.assertEqual(len(ends), 4)
        for fd in ends:
            with self.assertRaises(OSError):
                os.fstat(fd)


if __name__ == '__main__':
    unittest.main()
