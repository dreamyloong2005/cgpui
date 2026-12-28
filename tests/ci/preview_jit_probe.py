"""Opt-in Windows H7 experiment. No code, executable path or tool handle crosses CG1."""
from contextlib import nullcontext
from pathlib import Path
from tempfile import TemporaryDirectory
from time import perf_counter_ns as clock
from unittest.mock import patch

import preview_session as session
from preview_build import build_preview
from preview_jit_steps import POLICIES, apply, configure, frames, read_step, through_ready, timing, verify_step
from preview_jit_tool import FAILURE, JitTool, _peak
from preview_rebuild import Supervisor
from preview_rebuild_probe import _act
from preview_source_probe import _broken_header
from preview_source_workspace import source_workspace


def _preview_peak(run):
    # The supervisor owns this child. No lookup by PID and no process attach.
    return _peak(run.client.child._process)


def _rebuild(run, policy, count):
    samples, totals, peaks = [], [], []
    cold = run.build['timing_ns']
    _act(run, 'a', 'right', 75)
    _broken_header(run, policy)
    _act(run, 'b', 'left', 25)
    for step in [5, 50] * (count // 2):
        old, child, digest = run.pid, run.client.child, run.build['sha256']
        start = clock()
        policy.write_bytes(POLICIES[step])
        save = clock() - start
        run.rebuild(1)
        totals.append(clock() - start)
        if not run.pid or run.pid == old or child.pid is not None or digest == run.build['sha256']:
            raise RuntimeError('Expected a changed executable and retired predecessor')
        samples.append(save + through_ready(run.build['timing_ns']))
        peaks.append(_preview_peak(run))
        verify_step(run, step)
    return dict(save_to_ready=timing(samples), save_to_retirement=timing(totals),
                cold_build_and_launch_ns=cold['total'], cold_launch_ns=cold['launch_to_ready'],
                candidate_peak_working_set_bytes=max(peaks), compile_failure_rollback=True)


def _reload(run, policy, count, executable=None):
    preview = run.pid
    before, _ = frames(run.client)
    samples, compiler, delivery, peaks = [], [], [], []
    start = clock()
    with JitTool(executable) if executable else nullcontext() as tool:
        pid = tool.pid if tool else None
        if tool and (not pid or pid == preview):
            raise RuntimeError('Expected a separate tool')
        for index, step in enumerate([5] + [50, 5] * (count // 2)):
            if index:
                before, _ = frames(run.client)
                start = clock()
            policy.write_bytes(POLICIES[step])
            value = read_step(policy)
            if tool:
                evaluate = clock()
                value = tool.update(value)
            dispatch = clock()
            if tool:
                compiler.append(dispatch - evaluate)
            if value != step:
                raise RuntimeError('Wrong Progress policy')
            revision = apply(run.client, value, before)
            finish = clock()
            samples.append(finish - start)
            delivery.append(finish - dispatch)
            if not preview or run.pid != preview or frames(run.client)[1] != revision:
                raise RuntimeError('Unexpected preview process or revision')
            peaks.append(_preview_peak(run))
            verify_step(run, step)
            if tool and not index:
                if tool.diagnostic() != FAILURE or frames(run.client)[1] != revision:
                    raise RuntimeError('Compiler diagnostic changed the active layout')
                verify_step(run, step)
            if tool and tool.pid != pid:
                raise RuntimeError('Interpreter restarted')
        result = dict(cold_update_ns=samples[0], save_to_ready=timing(samples[1:]),
                      dispatch_to_ready=timing(delivery[1:]),
                      preview_peak_working_set_bytes=max(peaks))
        if tool:
            result.update(tool_bytes=tool.tool_bytes, tool_peak_working_set_bytes=tool.peak_bytes,
                          first_evaluation_ns=compiler[0], evaluation=timing(compiler[1:]),
                          diagnostic_rollback=True)
    if tool and tool.pid is not None:
        raise RuntimeError('Interpreter not retired')
    # Restore the same coarse starting point outside the timed interval.
    policy.write_bytes(POLICIES[50])
    apply(run.client, 50, frames(run.client)[0])
    verify_step(run, 50)
    return result


def probe(executable, backend, jobs, count, *, reload_control=False):
    if type(count) is not int or not 2 <= count <= 100 or count % 2:
        raise ValueError('Expected 2–100 (even) updates per path')
    if not isinstance(executable, Path):
        raise ValueError('A separate Clang REPL is required for H7')
    supervisor = Supervisor('win32', backend, jobs)
    with TemporaryDirectory(prefix='cgpui-jit-base-') as tmp:
        directory, _, build = build_preview(session.ROOT, Path(tmp), jobs)
    with source_workspace(directory) as (work, base), patch.object(session, 'ROOT', work):
        policy = configure(work / 'examples/inspector')
        with supervisor as run:
            adapter, software = run.client.device
            if software != '0':
                raise RuntimeError('Expected Windows hardware')
            if reload_control:
                # A fresh host with no predecessor: run the REPL first to
                # separate fixed-order effects from the extra compiler call.
                _act(run, 'a', 'right', 75)
                _act(run, 'b', 'left', 25)
                h4 = None
                h7 = _reload(run, policy, count, executable)
                h3 = _reload(run, policy, count)
            else:
                h4 = _rebuild(run, policy, count)
                h3 = _reload(run, policy, count)
                h7 = _reload(run, policy, count, executable)
            client = run.client
            size = run.build['image_bytes']
        if client.child.pid is not None:
            raise RuntimeError('Preview not retired')
    return dict(system='win32', backend=backend, adapter=bytes.fromhex(adapter).decode(),
                level='T2', input='injected', physical='unverified', count=count, base_objects=base,
                reload_control=reload_control, h4=h4, h3=h3, h7=h7, preview_bytes=size, clean_exit=True, **build)
