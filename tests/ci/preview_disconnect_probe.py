"""Negative transport checks, isolated from the ordinary CG1 client and grants."""
from subprocess import TimeoutExpired
from threading import Event, Thread
from time import monotonic

from preview_client import Client
from preview_pipes import Child


def expect_disconnect(child, packet):
    # Only the test can write these deliberately malformed frames. Do not add a
    # raw-message option to the supervisor or trust an exit code without EOF.
    eof = Event()

    def read():
        try:
            if child._reader.read(1) == b'':
                eof.set()
        except OSError:
            pass

    start = monotonic()
    if child._writer.write(packet) != len(packet):
        raise RuntimeError('Incomplete test request')
    if not packet.endswith(b'\n'):
        child._writer.close()
    worker = Thread(target=read, daemon=True)
    worker.start()
    worker.join(max(0, 1 - (monotonic() - start)))
    elapsed = monotonic() - start
    if worker.is_alive() or not eof.is_set() or elapsed > 1:
        raise RuntimeError('Missing prompt EOF or unexpected reply')
    try:
        status = child._process.wait(timeout=max(0, 5 - elapsed))
    except TimeoutExpired:
        raise TimeoutError('Native teardown exceeded the shared 5s budget') from None
    total = monotonic() - start
    if total > 5:
        raise TimeoutError('Native teardown exceeded the shared 5s budget')
    if status != 4:
        raise RuntimeError('Preview did not reject malformed transport')
    return dict(status=status, eof_ms=round(elapsed*1000, 3), exit_ms=round(total*1000, 3))


def probe_disconnect(exe, cwd, env, system, backend):
    cases = {'invalid': b'CG1\x01\n', 'oversize': b'x'*513 + b'\n', 'truncated': b'CG1 2'}
    report = {}
    for phase in ('startup', 'connected'):
        report[phase] = {}
        for name, packet in cases.items():
            with Child([exe], cwd=cwd, env=env) as child:
                handshake = None
                if phase == 'connected':
                    start = monotonic()
                    Client(child, system, backend)  # Validate both native windows first.
                    handshake = round((monotonic() - start)*1000, 3)
                try:
                    report[phase][name] = dict(expect_disconnect(child, packet), handshake_ms=handshake)
                except (RuntimeError, TimeoutError) as error:
                    raise RuntimeError(f'{phase} / {name}: {error}') from None
    return dict(protocol='CG1', physical='unverified', system=system, backend=backend, disconnect=report)
