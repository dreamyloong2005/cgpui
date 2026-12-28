"""Bound a single H2 update and reap only the child launched by the probe."""
from contextlib import contextmanager
import subprocess
import time

from compile_shaders import tool_deadline


def remaining(deadline, cap=None):
    seconds = deadline - time.monotonic()
    if seconds <= 0:
        raise TimeoutError('H2 probe deadline expired')
    return seconds if cap is None else min(cap, seconds)


@contextmanager
def compilation(deadline):
    outer = tool_deadline.get()
    deadline = min(outer, deadline) if outer is not None else deadline
    token = tool_deadline.set(deadline)
    try:
        yield
        remaining(deadline)
    finally:
        tool_deadline.reset(token)


def stop_child(child):
    if child.poll() is not None:
        return
    child.terminate()
    try:
        child.wait(timeout=5)
    except subprocess.TimeoutExpired:
        child.kill()
        child.wait(timeout=5)
