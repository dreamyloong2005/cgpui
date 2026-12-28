"""Offline validation of Windows Progress A/B inputs, receipts and trace summaries."""
from pathlib import Path
import sys

if __package__:
    from . import benchmark_evidence as files, vulkan_damage_host as host
    from ..ci.size_tools import progress_pairs as samples
else:
    import benchmark_evidence as files
    import vulkan_damage_host as host
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'ci'))
    from size_tools import progress_pairs as samples


UNITS = ('probe.cpp', 'window.cpp', 'progress.cpp', 'progress_paint.cpp', 'progress_layout.cpp',
         'progress_number.cpp', 'progress_input.cpp')


def inputs_for(builds, backend, pairs, desktop, environment):
    order = samples.launches(pairs)
    if backend not in ('dx12', 'vulkan'):
        raise ValueError('Expected Windows Vulkan or DX12')
    host.admit(desktop)
    host.validate_environment(environment)
    selected = {}
    for role, (exe, db) in builds.items():
        if exe.name != 'lab_progress_probe.exe':
            raise ValueError('Expected a staged lab_progress_probe.exe')
        selected[role] = dict(binary=files.identity(exe), database=files.identity(db),
                              commands=files.release_commands(db, 'examples/component_lab', UNITS))
    binaries = [b['binary'] for b in selected.values()]
    if any(not b['size'] for b in binaries) or len({b['sha256'] for b in binaries}) != 2:
        raise ValueError('Expected two distinct nonempty Progress probes')
    return dict(backend=backend, builds=selected, order=order, host=desktop, environment=environment,
                warmup=samples.WARMUP, samples=samples.SAMPLES, lease='parent', renderer_overrides='cleared')


def check_builds(builds, inputs):
    for role, (exe, db) in builds.items():
        for key, path in (('binary', exe), ('database', db)):
            files.same(inputs['builds'][role][key], files.identity(path), f'{role} {key}')


def check_diagnostics(output, order):
    expected = {output / f'{i:02}-{role}.err' for i, role in enumerate(order)}
    if set(output.glob('*.err')) != expected or any(path.stat().st_size for path in expected):
        raise ValueError('Unexpected or missing Progress diagnostics')


def verify(builds, output, backend, pairs):
    recorded = files.read(output / 'inputs.json')
    inputs = inputs_for(builds, backend, pairs, recorded['host'], recorded['environment'])
    files.same(inputs, recorded, 'Progress inputs')
    check_diagnostics(output, inputs['order'])
    receipts, runs = [], []
    for i, role in enumerate(inputs['order']):
        receipt, data = files.completed_log(output, i, role, inputs['host'])
        runs.append(samples.parse(data, backend))
        receipts.append(receipt)
    summary = samples.summarize(runs)
    files.same(dict(inputs=inputs, evidence=receipts, summary=summary),
               files.read(output / 'report.json'), 'Progress report')
    check_builds(builds, inputs)
    return summary
