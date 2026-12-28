"""Private, single-request preview transport for a child launched by this process."""
from contextlib import ExitStack, contextmanager
import math
import os
import subprocess
import threading
from time import monotonic


def _inherit(reader, writer):
    if os.name != 'nt':
        if min(reader, writer) <= 2:
            raise OSError('Preview pipes require separate descriptors')
        return (reader, writer), dict(pass_fds=(reader, writer))
    import msvcrt
    handles = [msvcrt.get_osfhandle(fd) for fd in (reader, writer)]
    for handle in handles:
        os.set_handle_inheritable(handle, True)
    startup = subprocess.STARTUPINFO(lpAttributeList={'handle_list': handles})
    return handles, dict(startupinfo=startup)


def _transaction(reader, writer, packet):
    while packet:
        n = writer.write(packet)
        if not n:
            raise EOFError
        packet = packet[n:]
    raw = reader.readline(2048)  # The header budget includes the final LF.
    if not raw.endswith(b'\n') or b'\r' in raw:
        raise ValueError
    header = raw[:-1].decode('ascii')
    prefix, _, length = header.rpartition(' ')
    if not prefix or not length.isdecimal() or int(length) > 16 * 1024 * 1024:
        raise ValueError
    remaining = int(length)
    payload = bytearray()
    while remaining:
        block = reader.read(min(remaining, 65536))
        if not block:
            raise EOFError
        payload.extend(block)
        remaining -= len(block)
    return header, bytes(payload)


class Child:
    def __init__(self, command, *, cwd, env, capture=False):
        self.command, self.cwd, self.env, self.capture = list(command), cwd, env, capture
        self._lock = threading.Lock()
        self._process = None
        self._used = False

    @property
    def pid(self):
        return self._process.pid if self._process and self._process.poll() is None else None

    def __enter__(self):
        if self._used:
            raise RuntimeError('Preview sessions cannot be reopened')
        self._used = True
        with ExitStack() as child, ExitStack() as parent:
            read, send = os.pipe()
            child.callback(os.close, read)
            self._writer = parent.enter_context(os.fdopen(send, 'wb', buffering=0))
            receive, write = os.pipe()
            child.callback(os.close, write)
            self._reader = parent.enter_context(os.fdopen(receive, 'rb', buffering=0))
            ends, options = _inherit(read, write)
            args = [*self.command, '--pipes', *map(str, ends)]
            if self.capture:
                args.append('--allow-capture')
            null = subprocess.DEVNULL
            self._process = subprocess.Popen(args, cwd=self.cwd, env=self.env, close_fds=True,
                                             stdin=null, stdout=null, stderr=null, **options)
            self._ends = parent.pop_all()
        return self

    @contextmanager
    def _exclusive(self, timeout):
        if not math.isfinite(timeout) or not 0 < timeout <= threading.TIMEOUT_MAX:
            raise ValueError('Invalid preview timeout')
        if not self._lock.acquire(blocking=False):
            raise RuntimeError('Preview request already in flight')
        try:
            if self._process is None:
                raise RuntimeError('Preview session is closed')
            yield
        finally:
            self._lock.release()

    def _stop(self, worker=None):
        process, self._process = self._process, None
        if process is None:
            return
        try:
            if process.poll() is None:
                process.kill()
                process.wait(timeout=2)
        finally:
            if worker is not None and worker.is_alive():
                worker.join(timeout=1)
            self._ends.close()

    def exchange(self, line: str, timeout: float) -> tuple[str, bytes]:
        if not isinstance(line, str) or len(line) > 512 or not line.isascii() or not line.isprintable():
            raise ValueError('Expected a single ASCII preview request')
        result = []

        def transfer():
            try:
                result.append(_transaction(self._reader, self._writer, (line + '\n').encode('ascii')))
            except (OSError, ValueError, EOFError):
                pass  # Never echo malformed headers, payloads or private request data.

        with self._exclusive(timeout):
            worker = threading.Thread(target=transfer, daemon=True)
            try:
                worker.start()
                worker.join(timeout)
                if worker.is_alive():
                    raise TimeoutError('Preview request timed out')
                if not result:
                    raise RuntimeError('Preview disconnected or sent an invalid response')
                return result[0]
            except BaseException:
                self._stop(worker)
                raise

    def finish(self, timeout=5):
        """Require prompt pipe EOF, then clean process exit within the same total budget."""
        closed = threading.Event()

        def expect_eof():
            try:
                if self._reader.read(1) == b'':
                    closed.set()
            except OSError:
                pass

        with self._exclusive(timeout):
            worker = threading.Thread(target=expect_eof, daemon=True)
            start = monotonic()
            try:
                self._writer.close()
                worker.start()
                worker.join(min(1, timeout))
                elapsed = monotonic() - start
                if worker.is_alive() or elapsed > min(1, timeout):
                    raise TimeoutError('Preview control pipe did not close')
                if not closed.is_set():
                    raise RuntimeError('Unexpected data or error after final response')
                status = self._process.wait(timeout=max(0, timeout - elapsed))
                if monotonic() - start > timeout:
                    raise TimeoutError('Preview pipe closed but native teardown did not finish')
                if status:
                    raise RuntimeError('Preview child reported failure')
                return round(1000 * elapsed, 3)
            except subprocess.TimeoutExpired:
                raise TimeoutError('Preview pipe closed but native teardown did not finish') from None
            finally:
                self._stop(worker)

    def __exit__(self, *exc):
        self._stop()
