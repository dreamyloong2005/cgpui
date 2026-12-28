"""Time a temporary Progress entry point. The normal application and CG1 stay unchanged."""
import os
from pathlib import Path
import shutil
import sys
from tempfile import TemporaryDirectory
import time
from types import SimpleNamespace

from preview_session import ROOT, Child, Client, build_preview
from preview_jit_steps import apply, frames, verify_step
from preview_rebuild_probe import _act
from preview_reload_trace import Request, join, summarize
from preview_source_workspace import source_workspace
import preview_layout_probe as placement


def entry(text):
    def insert(marker, replacement):
        nonlocal text
        if text.count(marker) != 1:
            raise ValueError('Unexpected preview entry: ' + marker)
        text = text.replace(marker, replacement)

    insert('int main(', '#include "preview_reload_trace.hpp"\nint main(')
    insert('host->start(*first);', '''if (restore) return;
    cx.runtime.set_after_frame_callback([b](const ViewContext& frame) {
      reload_trace::frame(frame, frame.window_runtime_id == b);
    });
    host->start(*first);''')
    insert('if (auto request = pipes.receive()) host->start(*request);',
           'if (auto request = pipes.receive()) { reload_trace::begin(); host->start(*request); }')
    insert('auto reply = host->poll();', 'auto reply = host->poll(); reload_trace::polled(bool(reply));')
    insert('return !status && done && clean', 'return !status && done && clean && reload_trace::save()')
    return text


class TimedClient(Client):
    def __init__(self, *args):
        self.requests = []
        super().__init__(*args)

    def call(self, verb, alias='a', *args, **kwargs):
        start = time.perf_counter_ns()
        result = super().call(verb, alias, *args, **kwargs)
        elapsed = time.perf_counter_ns() - start
        if result.status != 'ok':
            raise RuntimeError('Unsuccessful preview response')
        if verb != 'windows':
            self.requests.append(Request(result.number, verb, alias, elapsed))
        return result


def exercise(client, count, gap):
    run = SimpleNamespace(client=client)
    _act(run, 'a', 'right', 75)
    _act(run, 'b', 'left', 25)
    for index in range(count):
        before, _ = frames(client)
        if gap:
            time.sleep(gap / 1e6)
        step = 5 if index % 2 == 0 else 50
        revision = apply(client, step, before)
        if frames(client)[1] != revision:
            raise RuntimeError('Lost reload revision')
        verify_step(run, step)


def probe(system, backend, jobs, count, gap, allow_software, *, native_submit=False, thread_cpu=False,
          layout=None, upper=False):
    from windows_session import session
    if (layout is not None and (layout not in placement.LAYOUTS or system != 'win32' or sys.platform != 'win32')
            or thread_cpu and not native_submit or upper and not layout):
        raise ValueError('Unsupported preview controls')
    single = layout == 'single'
    client_type, workload = TimedClient, exercise
    with TemporaryDirectory(prefix='cgpui-reload-') as tmp:
        root = Path(tmp)
        directory, _, info = build_preview(ROOT, root, jobs)
        with source_workspace(directory) as (work, _):
            app = work / 'examples/inspector'
            main = app / 'preview.cpp'
            source = entry(main.read_text('utf-8'))
            if single:
                import preview_single_probe as one
                client_type, workload = one.SingleClient, one.exercise
                source = one.entry(source)
            if native_submit:
                from preview_submit_probe import instrument
                instrument(work, directory, backend, thread_cpu=thread_cpu)
                source = '#define CGPUI_PREVIEW_SUBMIT_TRACE 1\n' + source
            if layout:
                source = placement.instrument(app, source, layout, native_submit, upper)
                info.update(edge='upper' if upper else 'lower', occlusion_window=layout == 'occluded')
            main.write_text(source, encoding='utf-8')
            shutil.copyfile(ROOT / 'tests/support/preview_reload_trace.hpp', app / 'preview_reload_trace.hpp')
            _, binary, _ = build_preview(work, root, jobs)
            env = {k: v for k, v in os.environ.items() if not k.startswith('CGPUI_')}
            env['CGPUI_RENDERER'] = backend
            if sys.platform == 'linux':
                env['CGPUI_LINUX_BACKEND'] = system
            before = session() if system == 'win32' else None
            if layout:
                placement.require_desktop(before)
            with placement.diagnose(root), Child([binary, '--rebuild'], cwd=root, env=env) as child:
                client = client_type(child, system, backend)
                adapter, software = client.device
                if software != '0' and not allow_software:
                    raise RuntimeError('Unexpected software renderer')
                workload(client, count, gap)
                child.finish()
            after = session() if system == 'win32' else None
            rows = join((root / 'reload.trace').read_text('ascii'), client.requests, native_submit=native_submit,
                        thread_cpu=thread_cpu, single=single)
            if layout:
                placement.require_desktop(after)
                info['layout_checks'] = placement.correlate((root / 'layout.trace').read_text('ascii'), rows, layout == 'occluded')
    summary = {v: summarize([row for row in rows if row['verb'] == v]) for v in ('reload', 'act', 'tree')}
    if summary['reload']['count'] != count:
        raise RuntimeError('Incomplete reload run')
    if native_submit:
        from preview_reload_trace import TAIL_NS
        for verb, group in summary.items():
            group['slow_native_submit'] = sum(
                any(f and f['native_submit_ns'] >= TAIL_NS for f in row['frames'].values())
                for row in rows if row['verb'] == verb)
    return dict(system=system, backend=backend, adapter=bytes.fromhex(adapter).decode(), software=software != '0',
                level='T2', input='injected', physical='unverified', gap_us=gap, desktop=[before, after],
                layout=layout or 'uncontrolled', windows=1 if single else 2, thread_cpu=thread_cpu,
                native_submit=native_submit, summary=summary, requests=rows, **info)
