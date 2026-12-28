"""Check pre-window refusals of trusted Windows R0, P6, H2, Dock or optical probes."""
import argparse
from contextlib import contextmanager
import ctypes
import json
from pathlib import Path
import subprocess
import sys

if __package__:
    from .chart_pairs import identity
    from .probe_refusals import cases
else:
    from chart_pairs import identity
    from probe_refusals import cases


@contextmanager
def exclusive():
    if sys.platform != 'win32':
        raise ValueError('Requires Windows')
    api = ctypes.WinDLL('kernel32', use_last_error=True)
    api.CreateMutexW.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_wchar_p]
    api.CreateMutexW.restype = handle = ctypes.c_void_p
    api.WaitForSingleObject.argtypes = [handle, ctypes.c_uint32]
    api.WaitForSingleObject.restype = ctypes.c_uint32
    api.ReleaseMutex.argtypes = api.CloseHandle.argtypes = [handle]
    lock = api.CreateMutexW(None, 0, r'Local\CGPUI.VisibleDesktopTests.v1')
    if not lock:
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        if api.WaitForSingleObject(lock, 0) not in (0, 0x80):  # acquired or abandoned
            raise ValueError('Could not acquire the desktop test lease; no probes launched')
        try:
            yield
        finally:
            if not api.ReleaseMutex(lock):
                raise ctypes.WinError(ctypes.get_last_error())
    finally:
        if not api.CloseHandle(lock):
            raise ctypes.WinError(ctypes.get_last_error())


def verify(path, *, reserve=False, mixed=False, invalid_args=False):
    exe = path.resolve(strict=True)
    with cases(exe.name, reserve=reserve, mixed=mixed, invalid_args=invalid_args) as requests:
        return _check(exe, requests)


def _check(exe, requests):
    binary, checks = identity(exe), []
    with exclusive():
        for args, expected_exit, message in requests:
            if identity(exe) != binary:
                raise ValueError('Probe changed before launch')
            child = subprocess.run([str(exe), *args], capture_output=True, timeout=5, stdin=subprocess.DEVNULL)
            allowed = (message + b'\r\n', message + b'\n') if message else (b'',)
            if (child.returncode != expected_exit or child.stdout or child.stderr not in allowed
                    or identity(exe) != binary):
                raise ValueError(f'Expected rejection {expected_exit} for {args}, exit {child.returncode}')
            checks.append(dict(args=list(args), exit=child.returncode))
    return dict(binary=binary, checks=checks)


def main():
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    cli.add_argument('probe', type=Path)
    cli.add_argument('--reserve', action='store_true', help='Also check the static theme reserve variant')
    cli.add_argument('--mixed', action='store_true', help='Also check the Vulkan damage mixed workload')
    cli.add_argument('--invalid-args', action='store_true',
                     help='Instead check parser refusals for the theme, damage or optical probe')
    try:
        args = cli.parse_args()
        result = verify(args.probe, reserve=args.reserve, mixed=args.mixed, invalid_args=args.invalid_args)
        print(json.dumps(result, sort_keys=True))
    except (ValueError, OSError, subprocess.TimeoutExpired) as exc:
        print(exc, file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
