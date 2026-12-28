"""Ordered evidence from S6 producer queues, not the inline upload path."""
from external_image_events import sample


PASSED = r'scene3d\.external: independent queue passed'


def cycle(*, timeout=False, loss=False):
    yield sample(0)  # Recorded, not yet submitted.
    yield r'external\.rejected reason=queue-alias'
    yield sample(0)
    if timeout:
        yield r'external\.queue simulated_acquire_timeout=1'
    yield sample(0, scale=2)
    yield sample(0)
    yield r'external\.queue blocked_frames=3 resize=1 watchdog=0'
    yield sample(173, scale=2)
    if loss:
        yield r'external\.rejected reason=expired'
        yield r'external\.queue simulated_counter_loss=1 generation=1->2 bindings=2'
    else:
        # The last visible handoff is deliberately submitted without readback.
        yield sample(0, visible=0)
    yield r'external\.queue created=1 retired=1 recorded=1 errors=0'


def queue_events(surface, activations):
    windows = surface == 'win32'
    devices = 2 if windows else 1
    if activations != devices:
        raise ValueError(f'Expected Khronos validation on {devices} queue devices, got {activations}')
    first = cycle(timeout=True, loss=True) if windows else ()
    return (*first, *cycle(timeout=windows), PASSED)


def dx12_queue_events():
    return (*cycle(), sample(0), sample(73), r'external\.rejected reason=expired',
            sample(0), sample(95), sample(0, visible=0),
            r'external\.queue\.dx12\.recovery generation=1->2 sentinel=1 expired=1 retired=2', PASSED)
