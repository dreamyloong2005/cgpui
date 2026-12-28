"""Exercise the private rebuild transaction, never attach to an existing application."""
from unittest.mock import patch

import preview_rebuild as engine
from preview_state import migrate, wire


def _act(run, name, key, value):
    reply = run.client.call('act', name, 'demo/slider ' + key)
    if reply.status != 'ok' or reply.fields['percent'] != str(value) or reply.fields['focused'] != '1':
        raise RuntimeError('Missing focused slider update')


def _rollback(run, change, error, expected):
    pid = run.pid
    with change:
        try:
            run.rebuild(2)
        except error as failure:
            if str(failure) != expected:
                raise
        else:
            raise RuntimeError('Unexpected candidate acceptance')
    if not pid or run.pid != pid:
        raise RuntimeError('Lost the old application')
    _act(run, 'a', 'left', 25)
    _act(run, 'a', 'right', 75)


def exercise(run):
    _act(run, 'a', 'right', 75)
    _act(run, 'b', 'left', 25)
    state = engine.snapshot(run.client)
    if wire(state) != 'v1 75 demo/slider 25 demo/slider':
        raise RuntimeError('Unexpected initial state')
    stages = [run.build]
    adapter, software = run.client.device
    for version in (1, 2, 2):
        old = run.pid
        run.rebuild(version)
        if not run.pid or run.pid == old or engine.snapshot(run.client) != migrate(state, version):
            raise RuntimeError('Wrong state or process after rebuild')
        stages.append(run.build)
        _act(run, 'a', 'left', 25)
        _act(run, 'a', 'right', 75)

    # Inject the failed build result without editing a developer's source.
    _rollback(run, patch.object(engine, 'stage', side_effect=SystemExit(1)), RuntimeError, 'Progress build failed')

    def refuse(state, version, **kwargs):
        if 'report' in kwargs:
            raise ValueError('Injected migration failure')
        return migrate(state, version, **kwargs)

    _rollback(run, patch.object(engine, 'migrate', refuse), ValueError, 'Injected migration failure')
    current = wire(migrate(state, 2))
    # Invalid startup bytes are refused by a real new child before window creation.
    _rollback(run, patch.object(engine, 'wire', side_effect=[current, 'v3 0.75 - 0.25 -']),
              RuntimeError, 'Preview disconnected or sent an invalid response')
    # A valid v1 payload with identical values is still the wrong upgrade.
    _rollback(run, patch.object(engine, 'wire', side_effect=[current, wire(state)]),
              RuntimeError, 'Candidate state mismatch')
    exchange = engine.Child.exchange
    candidates = []

    def deadline(child, line, timeout):
        if '--restore' in child.command and line.startswith('CG1 1 10000 0 0 windows restore '):
            candidates.append(child)
            # Force the actual transport's bounded wait to expire at startup.
            timeout = 0.000001
        return exchange(child, line, timeout)

    _rollback(run, patch.object(engine.Child, 'exchange', deadline), TimeoutError, 'Preview request timed out')
    if len(candidates) != 1 or candidates[0].pid is not None:
        raise RuntimeError('Candidate survived a startup timeout')
    handoff = engine._handoff

    def late_edit(client, command):
        if command == 'hold':
            _act(run, 'a', 'left', 25)
            _act(run, 'a', 'right', 75)
        handoff(client, command)

    _rollback(run, patch.object(engine, '_handoff', late_edit), RuntimeError, 'Preview handoff hold refused: stale')

    def refuse_activation(client, command):
        handoff(client, 'resume' if command == 'activate' else command)

    _rollback(run, patch.object(engine, '_handoff', refuse_activation),
              RuntimeError, 'Preview handoff resume refused: denied')
    try:
        run.rebuild(1)
    except ValueError:
        _act(run, 'b', 'right', 75)
        _act(run, 'b', 'left', 25)
    else:
        raise RuntimeError('Unexpected schema downgrade')
    return dict(level='T2', physical='unverified', input='injected', system=run.system, backend=run.backend,
                software=software == '1', adapter=bytes.fromhex(adapter).decode(), stages=stages,
                versions=[1, 2, 2], percent=[75, 25], focused=['demo/slider', 'demo/slider'],
                first_present='checked', new_processes=3, old_interactive=True,
                failures=['injected-build-result', 'injected-migration', 'invalid-wire', 'wrong-schema',
                          'short-startup-timeout', 'late-edit-and-undo', 'activation-refused', 'downgrade'])
