"""Time a separate Wayland client alongside one bounded native test."""
import ctypes
import multiprocessing
import os
import time


def summarize(samples, start, end):
    """Keep the longest round trip separate from time inside the test."""
    if end <= start:
        raise ValueError("Invalid probe interval")
    previous = None
    count = peak = overlap = 0
    for left, right in samples:
        if right <= left or (previous is not None and left < previous):
            raise ValueError("Invalid round-trip sequence")
        previous = right
        inside = min(right, end) - max(left, start)
        if inside > 0:
            count += 1
            peak = max(peak, right - left)
            overlap = max(overlap, inside)
    if not count:
        raise ValueError("No Wayland round trip overlapped the probe")
    return dict(samples=count, peak_ns=peak, overlap_ns=overlap, duration_ns=end - start)


def _client(pipe):
    # wl_display_roundtrip can block indefinitely. Only this disposable
    # process owns its display. It never dispatches events for the renderer.
    try:
        lib = ctypes.CDLL("libwayland-client.so.0")
        lib.wl_display_connect.argtypes = [ctypes.c_char_p]
        lib.wl_display_connect.restype = ctypes.c_void_p
        lib.wl_display_roundtrip.argtypes = [ctypes.c_void_p]
        lib.wl_display_disconnect.argtypes = [ctypes.c_void_p]
        lib.wl_display_disconnect.restype = None
        display = lib.wl_display_connect(None)
        if not display:
            raise OSError("Independent Wayland connection failed")
        try:
            if lib.wl_display_roundtrip(display) < 0:
                raise OSError("Wayland round-trip warmup failed")
            pipe.send(None)
            start = pipe.recv()
            samples = []
            while True:
                left = time.monotonic_ns()
                if lib.wl_display_roundtrip(display) < 0:
                    raise OSError("Wayland round trip failed")
                samples.append((left, time.monotonic_ns()))
                if pipe.poll(0.005):
                    break
            pipe.send(summarize(samples, start, pipe.recv()))
        finally:
            lib.wl_display_disconnect(display)
    except (OSError, AttributeError, ValueError) as error:
        pipe.send(str(error))
    finally:
        pipe.close()


def _receive(pipe):
    if not pipe.poll(5):
        raise TimeoutError("Independent Wayland client did not respond within five seconds")
    try:
        result = pipe.recv()
    except EOFError as error:
        raise OSError("Independent Wayland client exited early") from error
    if isinstance(result, str):
        raise OSError(result)
    return result


def observe(run):
    """Warm up before running; do not extend, retry or reinterpret the test."""
    if "WAYLAND_SOCKET" in os.environ:
        raise ValueError("An inherited WAYLAND_SOCKET cannot serve two independent clients")
    context = multiprocessing.get_context("spawn")
    parent, child = context.Pipe()
    with parent, child:
        worker = context.Process(target=_client, args=(child,))
        worker.start()
        child.close()
        try:
            _receive(parent)
            parent.send(time.monotonic_ns())
            result = run()
            parent.send(time.monotonic_ns())
            stats = _receive(parent)
            worker.join(1)
            if worker.exitcode != 0:
                raise OSError("Independent Wayland client did not exit cleanly")
            return result, stats
        finally:
            if worker.is_alive():
                worker.kill()
            worker.join()
            worker.close()
