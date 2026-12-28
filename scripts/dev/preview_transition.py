"""Single-owner transitions and non-overlapping supervisor wall times."""
from functools import wraps
from time import perf_counter_ns


def exclusive(method):
    @wraps(method)
    def guarded(self, *args, **kwargs):
        if not self._lock.acquire(blocking=False):
            raise RuntimeError('Preview transition already in progress')
        try:
            return method(self, *args, **kwargs)
        finally:
            self._lock.release()
    return guarded


class Transition:
    """Marks only successful phases, never input values or build events."""

    def __init__(self):
        self._start = perf_counter_ns()
        self._previous = self._start
        self._durations = {}

    def mark(self, phase):
        now = perf_counter_ns()
        if phase in self._durations or phase == 'total' or now < self._previous:
            raise ValueError('Invalid preview timing boundary')
        self._durations[phase] = now - self._previous
        self._previous = now

    def report_ns(self):
        return dict(self._durations, total=self._previous - self._start)
