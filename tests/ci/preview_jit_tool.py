"""H7 on Windows: one disposable clang-repl child, no compiler in the client."""
import ctypes
import os
from pathlib import Path
import shutil
import subprocess
import sys
from threading import Lock, Thread

FAILURE = 'CGPUI_EXPECTED_JIT_FAILURE'
TIMEOUT = 5

# LLVM 22 buffers both value printing and prompts until EOF on Windows pipes.
# Use the child's CRT descriptor 2 directly, ordered with compiler diagnostics.
PRELUDE = r'''extern "C" int _write(int, const void*, unsigned);
void emit(int n, int step) { char s[]="H7 000 00\n"; s[3]+=n/100; s[4]+=n/10%10; s[5]+=n%10; s[7]+=step/10; s[8]+=step%10; _write(2,s,sizeof(s)-1); }
'''


def _executable(path):
    if not isinstance(path, Path) or not path.is_absolute() or path.name.lower() != 'clang-repl.exe':
        raise ValueError('Expected the installed clang-repl.exe')
    found = shutil.which('clang-repl') if sys.platform == 'win32' else None
    if not found or Path(found) != path or path.resolve(strict=True) != path or not path.is_file():
        raise ValueError('H7 requires Windows clang-repl on PATH')
    return path


def _peak(process):
    # Query only the handle already owned by Popen. No PID lookup or attachment.
    class Counters(ctypes.Structure):
        _fields_ = [('cb', ctypes.c_ulong), ('faults', ctypes.c_ulong),
                    ('peak', ctypes.c_size_t), ('remaining', ctypes.c_size_t * 7)]

    data = Counters(ctypes.sizeof(Counters))
    kernel = ctypes.WinDLL('kernel32', use_last_error=True)
    if not kernel.K32GetProcessMemoryInfo(ctypes.c_void_p(int(process._handle)), ctypes.byref(data), data.cb):
        raise ctypes.WinError(ctypes.get_last_error())
    return data.peak


def _exchange(process, serial, step):
    # No text supplied by callers, files, or the preview enters the interpreter.
    code = PRELUDE if serial == 1 else ''
    if step is None:
        code += f'#error {FAILURE}\nemit({serial},0);\n'
    else:
        fine = 'true' if step == 5 else 'false'
        code += f'int step_{serial}(){{return {fine} ? 5 : 50;}}\nemit({serial},step_{serial}());\n'
    packet = code.encode('ascii')
    if process.stdin.write(packet) != len(packet):
        return None
    # Two prelude lines, two inputs per request. Require the actual diagnostic
    # at this request's location, not just the compiler echoing our source.
    expected = []
    if step is None:
        expected = [f'input_line_{2 * serial + 1}:1:2: error: {FAILURE}',
                    f'1 | #error {FAILURE}', '|  ^', 'error: Parsing failed.']
    expected.append(f'H7 {serial:03} {step or 0:02}')
    for index, item in enumerate(expected):
        raw = process.stderr.readline(512)
        if step is None and not index and raw.strip() == b'In file included from <<< inputs >>>:1:':
            raw = process.stderr.readline(512)
        if not raw.endswith(b'\n') or raw.strip() != item.encode():
            return None
    return FAILURE if step is None else int(raw.split()[-1])


class JitTool:
    def __init__(self, clang_repl: Path):
        self._exe = _executable(clang_repl)
        self.tool_bytes = self._exe.stat().st_size
        self.peak_bytes = 0
        self._process = None
        self._lock = Lock()
        self._serial = 0
        self._used = False

    @property
    def pid(self):
        return self._process.pid if self._process and self._process.poll() is None else None

    def __enter__(self):
        if self._used:
            raise RuntimeError('Cannot reopen JIT tool')
        self._used = True
        env = {k: os.environ[k] for k in ('SystemRoot', 'WINDIR', 'TEMP', 'TMP') if k in os.environ}
        self._process = subprocess.Popen([self._exe, '--color=0'], cwd=self._exe.parent, env=env,
                                         stdin=subprocess.PIPE, stdout=subprocess.DEVNULL,
                                         stderr=subprocess.PIPE, bufsize=0, close_fds=True)
        return self

    def update(self, step: int) -> int:
        if type(step) is not int or step not in (5, 50):
            raise ValueError('Expected Progress step 5 or 50')
        return self._request(step)

    def diagnostic(self) -> str:
        return self._request(None)

    def _request(self, step):
        if not self._lock.acquire(blocking=False):
            raise RuntimeError('JIT request in flight')
        try:
            if not self.pid or self._serial >= 999:
                raise RuntimeError('JIT tool unavailable or exhausted')
            self._serial += 1
            process, results = self._process, []

            def transfer():
                try:
                    results.append(_exchange(process, self._serial, step))
                except (ValueError, OSError):
                    pass

            worker = Thread(target=transfer, daemon=True)
            try:
                worker.start()
                worker.join(TIMEOUT)
                if worker.is_alive():
                    raise TimeoutError('JIT request timed out')
                if not self.pid or results != [FAILURE if step is None else step]:
                    raise RuntimeError('Invalid JIT response')
                self.peak_bytes = _peak(process)
                return results[0]
            except BaseException:
                self._stop(False)
                if worker.is_alive():
                    worker.join(1)
                raise
        finally:
            self._lock.release()

    def _stop(self, clean):
        process, self._process = self._process, None
        if process is None:
            return
        try:
            process.stdin.close()
            if clean and (process.wait(timeout=TIMEOUT) != 0 or process.stderr.read(1)):
                raise RuntimeError('Unclean JIT exit')
        finally:
            if process.poll() is None:
                process.kill()
                process.wait(timeout=2)
            process.stderr.close()

    def __exit__(self, kind, *_):
        with self._lock:
            self._stop(kind is None)
