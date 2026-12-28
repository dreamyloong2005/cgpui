"""T2: rebuild real, isolated Progress sources; no writes to developer sources."""
from pathlib import Path
import re
from subprocess import CalledProcessError
from tempfile import TemporaryDirectory
from unittest.mock import patch

import preview_session as session
from preview_build import build_preview
from preview_rebuild import Supervisor, snapshot
from preview_rebuild_probe import _act
from preview_source_workspace import source_workspace
from preview_state import wire

FAULT = 'CGPUI_EXPECTED_TRANSITIVE_HEADER_FAILURE'
DIRECT = '#include "policy.hpp"\nconstexpr bool fine = policy;\n'


def _entry(source):
    marker = 'lab::Progress scene;'
    if source.count(marker) != 1:
        raise ValueError('Unexpected Progress entry point')
    # set_layout reports retired controls, not acceptance; the step is checked by input.
    setup = marker + '\n  scene.set_layout({.fine_adjust = fine});'
    return '#include "step.hpp"\n' + source.replace(marker, setup)


def _check(run, version, step):
    expected = ('v1 75 demo/slider 75 -' if version == 1 else 'v2 0.75 demo/slider 0.75 -')
    if wire(snapshot(run.client)) != expected:
        raise RuntimeError('Progress state not restored before input')
    _act(run, 'a', 'left', 75 - step)
    _act(run, 'a', 'right', 75)
    if wire(snapshot(run.client)) != expected:
        raise RuntimeError('Wrong state after changing the step')


def _broken_header(run, header):
    """Do not count an arbitrary failed build or an unchanged artifact as rollback."""
    old, old_pid, digest = run.client, run.pid, run.build['sha256']
    header.write_text(f'#error {FAULT}\n', encoding='utf-8')
    matched = False

    def observe(*args):
        nonlocal matched
        try:
            return build_preview(*args)
        except CalledProcessError as error:
            diagnostic = (error.stderr or b'').decode(errors='replace')
            matched = bool(re.search(r'policy\.hpp[(:].*#error:?\s+' + FAULT + r'\b', diagnostic))
            raise

    with patch.object(session, 'build_preview', observe):
        try:
            run.rebuild(1)
        except RuntimeError as error:
            if str(error) != 'Progress build failed' or not matched:
                raise RuntimeError('Expected the transitive header compiler diagnostic') from None
        else:
            raise RuntimeError('Broken transitive header was accepted')
    if not old_pid or run.pid != old_pid or old is not run.client or run.build['sha256'] != digest:
        raise RuntimeError('Failed build replaced the working preview')
    _check(run, 1, 50)


def _exercise(supervisor, app):
    main, direct, leaf = (app / name for name in ('preview.cpp', 'step.hpp', 'policy.hpp'))
    source = _entry(main.read_text(encoding='utf-8'))
    main.write_text(source, encoding='utf-8')
    direct.write_text(DIRECT, encoding='utf-8')
    leaf.write_text('constexpr bool policy = false;\n', encoding='utf-8')
    with supervisor as run:
        adapter, software = run.client.device
        _act(run, 'a', 'right', 75)
        stages = [dict(change='initial', step=50, schema=1, **run.build)]
        _broken_header(run, leaf)
        for path, text, version, step in (
                (leaf, 'constexpr bool policy = true;\n', 1, 5),
                (direct, DIRECT.replace('= policy', '= !policy'), 2, 50),
                (main, source.replace('.fine_adjust = fine', '.fine_adjust = !fine'), 2, 5)):
            previous, pid = run.client.child, run.pid
            path.write_text(text, encoding='utf-8')
            run.rebuild(version)
            if not pid or not run.pid or run.pid == pid or previous.pid is not None:
                raise RuntimeError('Expected a new preview and a retired predecessor')
            if run.build['sha256'] == stages[-1]['sha256']:
                raise RuntimeError('Build did not consume the changed source: ' + path.name)
            _check(run, version, step)
            stages.append(dict(change=path.name, step=step, schema=version, **run.build))
        last = run.client.child
    if last.pid is not None:
        raise RuntimeError('Final preview did not exit')
    return dict(stages=stages, software=software == '1', adapter=bytes.fromhex(adapter).decode(),
                new_processes=3, compile_failure_rollback=True, first_present='checked',
                percent=[75, 75], focused=['demo/slider', None], clean_exit=True)


def probe(system, backend, jobs):
    supervisor = Supervisor(system, backend, jobs)
    with TemporaryDirectory(prefix='cgpui-preview-base-') as tmp:
        directory, _, _ = build_preview(session.ROOT, Path(tmp), jobs)
    with source_workspace(directory) as (work, count), patch.object(session, 'ROOT', work):
        result = _exercise(supervisor, work / 'examples/inspector')
    return dict(result, level='T2', input='injected', physical='unverified',
                system=system, backend=backend, base_objects=count)
