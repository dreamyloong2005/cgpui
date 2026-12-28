"""H4: stage a fresh Progress executable and switch only after both windows present."""
from contextlib import ExitStack
from dataclasses import dataclass
from copy import deepcopy
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from threading import Lock

from preview_session import BACKENDS, HOST, Child, Client, stage
from preview_state import from_frames, migrate, wire
from preview_transition import Transition, exclusive


def snapshot(client):
    frames = []
    for window in ('a', 'b'):
        receipt = client.call('tree', window)
        if receipt.status != 'ok':
            raise RuntimeError('Progress snapshot unavailable')
        frames.append(receipt.fields)
    return migrate(from_frames(*frames), client.schema)


def _handoff(client, command):
    status = client.call('handoff', 'a', command).status
    if status != 'ok':
        raise RuntimeError(f"Preview handoff {command.split()[0]} refused: {status}")


@dataclass
class _Session:
    child: Child
    client: Client
    build: dict
    timing: Transition
    resources: ExitStack

    def retire(self):
        try:
            self.child.finish()
        finally:
            self.resources.close()


class Supervisor:
    """Single owner, synchronous operations. No attachment, captures or disk snapshots."""

    def __init__(self, system, backend, jobs=2):
        if (system not in HOST.get(sys.platform, ()) or backend not in BACKENDS[system] or
                type(jobs) is not int or not 1 <= jobs <= 16):
            raise ValueError('Unsupported system, renderer or job count')
        self.system, self.backend, self.jobs = system, backend, jobs
        self._active = None
        self._lock = Lock()

    def _start(self, old=None, version=None):
        timing = Transition()
        with ExitStack() as pending:
            work = Path(pending.enter_context(TemporaryDirectory(prefix='cgpui-rebuild-'))).resolve()
            try:
                exe, info = stage(work, self.jobs)
            except SystemExit:
                raise RuntimeError('Progress build failed') from None
            info['image_bytes'] = exe.stat().st_size
            timing.mark('build_stage')
            env = {k: v for k, v in os.environ.items() if not k.startswith('CGPUI_')}
            if sys.platform == 'linux':
                env['CGPUI_LINUX_BACKEND'] = self.system
            if self.backend != 'metal':
                env['CGPUI_RENDERER'] = self.backend
            # Export after the build, not before a potentially long compile.
            command, seed = [exe, '--restore' if old else '--rebuild'], None
            if old:
                state = snapshot(old.client)
                timing.mark('export')
                notices = []
                target = migrate(state, version, report=notices)
                info['migration'] = notices
                original = wire(state)
                seed = wire(target)
                timing.mark('migration')
                _handoff(old.client, 'mark ' + original)
                timing.mark('checkpoint')
            child = pending.enter_context(Child(command, cwd=work, env=env))
            client = Client(child, self.system, self.backend, seed=seed)
            timing.mark('launch_to_ready')
            if old:
                if not child.pid or child.pid == old.child.pid or client.device != old.client.device:
                    raise RuntimeError('Wrong candidate identity or device')
                if client.schema != version or snapshot(client) != target:
                    raise RuntimeError('Candidate state mismatch')
                timing.mark('verify')
                # Compare both models on the old UI thread, including edits not
                # yet presented. Only this last round trip pauses old input.
                _handoff(old.client, 'hold')
                try:
                    _handoff(client, 'activate')
                    if not child.pid:
                        raise RuntimeError('Candidate stopped during activation')
                except BaseException:
                    _handoff(old.client, 'resume')
                    raise
                timing.mark('handoff')
            return _Session(child, client, info, timing, pending.pop_all())

    @exclusive
    def __enter__(self):
        if self._active:
            raise RuntimeError('Preview already started')
        self._active = self._start()
        return self

    @property
    def client(self):
        return self._active.client

    @property
    def pid(self):
        return self._active.child.pid if self._active else None

    @property
    def build(self):
        return dict(deepcopy(self._active.build), timing_ns=self._active.timing.report_ns())

    @exclusive
    def rebuild(self, version):
        if not self.pid:
            raise RuntimeError('No active preview')
        if type(version) is not int or not self.client.schema <= version <= 2:
            raise ValueError('Unknown Progress schema or downgrade')
        old = self._active
        self._active = self._start(old, version)
        # Past the commit point: retirement failures are not a rollback.
        try:
            old.retire()
            self._active.timing.mark('retire')
        except (OSError, RuntimeError) as error:
            raise RuntimeError('Switched, but old preview did not exit cleanly') from error

    @exclusive
    def __exit__(self, *exc):
        session, self._active = self._active, None
        if exc[0] is None:
            session.retire()
        else:
            session.resources.close()
