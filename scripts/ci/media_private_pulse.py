"""Private Unix socket, two null sinks, no host service or hardware modules."""
from contextlib import contextmanager
import os
from pathlib import Path
import select
import subprocess
from tempfile import TemporaryDirectory
import time


def expect(probe, line):
    deadline = time.monotonic() + 15  # Partial lines never renew the budget.
    pending = (line + '\n').encode('ascii')
    while pending:
        left = deadline - time.monotonic()
        if left <= 0 or not select.select([probe.stdout], [], [], left)[0]:
            raise RuntimeError(f'Timeout waiting for {line}')
        chunk = os.read(probe.stdout.fileno(), len(pending))
        if not chunk or not pending.startswith(chunk):
            raise RuntimeError(f'Expected {line}, got {chunk!r} instead of {pending!r}')
        pending = pending[len(chunk):]
    print(line, flush=True)


def _stop(process):
    if process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=3)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=3)


@contextmanager
def child(args, env, **options):
    with subprocess.Popen(args, env=env, **options) as process:
        try:
            yield process
        finally:
            _stop(process)


def isolated_env(folder):
    env = {k: v for k, v in os.environ.items()
           if not k.startswith(('CGPUI_', 'PULSE_', 'XDG_', 'DBUS_')) and k not in ('DISPLAY', 'WAYLAND_DISPLAY')}
    env.update(HOME=str(folder), XDG_RUNTIME_DIR=str(folder), PULSE_RUNTIME_PATH=str(folder),
               PULSE_STATE_PATH=str(folder), LC_ALL='C')
    return env


@contextmanager
def server(module_dir=None):
    # Keep the path short and free of whitespace, even if TMPDIR is not.
    with TemporaryDirectory(prefix='cgpui-pa-', dir='/tmp') as temp:
        socket = Path(temp) / 'native'
        address = f'unix:{socket}'
        env = isolated_env(socket.parent)
        args = ['pulseaudio', '-n', '--daemonize=no', '--use-pid-file=no', '--exit-idle-time=-1',
                '--log-target=stderr', '--high-priority=no', '--realtime=no', '--disable-shm=yes']
        if module_dir:
            args.extend(['--dl-search-path', str(module_dir)])
        args.extend(['-L', f'module-native-protocol-unix socket={socket}'])
        with child(args, env) as daemon:
            deadline = time.monotonic() + 5
            while not socket.is_socket():
                if daemon.poll() is not None or time.monotonic() >= deadline:
                    raise RuntimeError('Private PulseAudio server did not start')
                time.sleep(.02)
            env['PULSE_SERVER'] = address

            def control(*command):
                if daemon.poll() is not None or not socket.is_socket():
                    raise RuntimeError('Private PulseAudio server stopped')
                return subprocess.check_output(['pactl', '--server', address, *command], env=env,
                                               timeout=3, text=True).strip()

            def stop():
                if daemon.poll() is not None:
                    raise RuntimeError('Private PulseAudio server exited before requested stop')
                _stop(daemon)

            modules = {}
            for name, label in (('cgpui_a', 'CGPUI_Initial_A'), ('cgpui_b', 'CGPUI_Initial_B')):
                index = control('load-module', 'module-null-sink', f'sink_name={name}',
                                'rate=48000', 'channels=2', f'sink_properties=device.description={label}')
                if not index.isdecimal() or index in modules.values():
                    raise ValueError('Expected a distinct private null sink module')
                modules[name] = index
            yield env, control, modules['cgpui_b'], stop
