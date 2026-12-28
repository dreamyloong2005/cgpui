"""Measure from immediately before the child launch to its first successful frame callback.

QPC ticks share a time base across Windows processes. The delivery time of stdout
does not matter: the child writes its timestamp, not a notification to be timed.
"""
import ctypes
import re


def _clock():
    kernel = ctypes.WinDLL('kernel32', use_last_error=True)
    for query in (kernel.QueryPerformanceCounter, kernel.QueryPerformanceFrequency):
        query.argtypes = [ctypes.POINTER(ctypes.c_int64)]
        query.restype = ctypes.c_int
    return kernel


def _query(call):
    value = ctypes.c_int64()
    if not call(ctypes.byref(value)):
        raise ctypes.WinError(ctypes.get_last_error())
    if value.value <= 0:
        raise ValueError('Invalid Windows performance counter or frequency')
    return value.value


class Launch:
    """One child process. Call begin and end around subprocess.run, after opening the logs."""

    def __init__(self):
        self.clock = _clock()
        self.frequency = _query(self.clock.QueryPerformanceFrequency)
        self.start = self.stop = None

    def begin(self):
        if self.start is not None:
            raise ValueError('Reused launch counter')
        self.start = _query(self.clock.QueryPerformanceCounter)

    def end(self):
        stop = _query(self.clock.QueryPerformanceCounter)
        if self.start is None or self.stop is not None or stop <= self.start:
            raise ValueError('Invalid launch interval')
        if _query(self.clock.QueryPerformanceFrequency) != self.frequency:
            raise ValueError('Changed launch counter frequency')
        self.stop = stop

    def decode(self, raw: bytes) -> tuple[bytes, dict]:
        """Keep stdout intact on disk and return the original trace format for svg_trace.parse."""
        if self.stop is None:
            raise ValueError('Incomplete launch interval')
        marker, _, trace = raw.partition(b'\n')
        match = re.fullmatch(rb'svg-window-qpc-v1 ([1-9][0-9]{0,18}) ([1-9][0-9]{0,18})\r?', marker)
        if not match or not trace.startswith(b'svg-window-v1 ') or b'\nsvg-window-qpc-' in trace:
            raise ValueError('Expected one launch marker before the native window trace')
        present, frequency = map(int, match.groups())
        if frequency != self.frequency or not self.start < present < self.stop:
            raise ValueError('First frame counter outside the parent clock or launch interval')
        duration = ((present - self.start) * 1_000_000_000 + frequency // 2) // frequency
        if duration <= 0:
            raise ValueError('Invalid first frame duration')
        return trace, dict(qpc_begin=self.start, qpc_present=present, qpc_end=self.stop,
                           qpc_frequency=frequency, launch_to_present_ns=duration)
