"""Observe private server notifications directly and through the output picker."""
import subprocess

from media_private_pulse import child, expect, server


def _idle(control):
    if control('list', 'short', 'sink-inputs'):
        raise RuntimeError('Unexpected playback stream on private server')


def _restore(control):
    index = control('load-module', 'module-null-sink', 'sink_name=cgpui_b',
                    'rate=48000', 'channels=2', 'sink_properties=device.description=CGPUI_Restored_B')
    if not index.isdecimal():
        raise ValueError('Failed to restore private sink B')


def _send(probe, key):
    if probe.stdin.write(key) != 1:
        raise RuntimeError(f'Could not send probe command {key!r}')


def exercise(exe, module_dir):
    with server(module_dir) as (env, control, module, stop):
        env['CGPUI_TEST_PRIVATE_PULSE'] = '1'
        with child([exe], env, stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0) as probe:
            expect(probe, 'watch.ready')
            _idle(control)
            control('unload-module', module)
            # Make the remove event precede the first call to wait().
            _send(probe, b'U')
            expect(probe, 'watch.removed')
            _idle(control)
            _restore(control)
            expect(probe, 'watch.restored')
            _idle(control)
            stop()
            expect(probe, 'watch.ok virtual=1 service=unavailable hotplug=untested')
            if probe.wait(timeout=5):
                raise RuntimeError('Notification probe failed')


def exercise_picker(exe, fixture, module_dir, check_route):
    with server(module_dir) as (env, control, module, _):
        env.update(CGPUI_TEST_PRIVATE_PULSE='1', CGPUI_MEDIA_FIXTURE=str(fixture))
        with child([exe], env, stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0) as probe:
            expect(probe, 'picker.paused b')
            check_route(control, 'cgpui_b')
            control('unload-module', module)
            expect(probe, 'picker.missing b')
            _idle(control)
            _restore(control)
            expect(probe, 'picker.restored b')
            _idle(control)  # A notification alone must never reroute or resume.
            _send(probe, b'R')
            expect(probe, 'picker.retry b')
            check_route(control, 'cgpui_b')
            _send(probe, b'Q')
            expect(probe, 'picker.ok virtual=1 hotplug=untested')
            if probe.wait(timeout=5):
                raise RuntimeError('Output picker probe failed')
            _idle(control)
