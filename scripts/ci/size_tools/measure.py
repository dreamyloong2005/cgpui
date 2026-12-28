"""Run staged consumers sequentially on an interactive desktop; never hide their windows."""
from hashlib import sha256
import os
import shutil
import subprocess

from .progress import parse_trace


def launch(executable, backend, log_dir, args=()):
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith('CGPUI_')}
    if os.name == 'nt':
        env['CGPUI_RENDERER'] = backend
    if not args:
        env['CGPUI_EXIT_AFTER_FIRST_FRAME'] = '1'
    timeout = 20 + (sum(args) / 10 if args else 0)
    with (log_dir / (executable.stem + '.err')).open('xb') as stream:
        result = subprocess.run([executable, *map(str, args)], cwd=executable.parent,
                                env=env, stdout=subprocess.PIPE, stderr=stream, timeout=timeout)
    if result.returncode != 0:
        raise ValueError(f'{executable.name} exited with {result.returncode}')
    return result.stdout


def measure_backend(directory, staged, program, backend, warmup, samples, runs):
    logs = directory / backend
    logs.mkdir()
    for binary in staged.values():
        launch(binary, backend, logs)
    measurements = []
    for i in range(1, runs + 1):
        print(f'Progress {backend} {i}/{runs}: {warmup} warmup, {samples} samples', flush=True)
        run = logs / f'run-{i:02d}'
        run.mkdir()
        raw = launch(program, backend, run, (warmup, samples))
        trace = run / 'progress.txt'
        trace.write_bytes(raw)
        row = parse_trace(raw.decode('utf-8'), backend, warmup, samples)
        if measurements and any(row[k] != measurements[0][k] for k in (
                'adapter_name', 'adapter_luid', 'vendor_id', 'software', 'screen')):
            raise ValueError('Adapter or viewport changed between runs')
        row['trace'] = trace.relative_to(directory).as_posix()
        measurements.append(row)
    return dict(smoke_passed=list(staged), progress=measurements)


def measure(directory, staged, probe, backends, warmup, samples, runs):
    # Do not rebuild between backends: even relinking can change hashes and compressed sizes.
    program = directory / probe.name
    shutil.copy2(probe, program)
    results = {}
    for name in backends:
        results[name] = measure_backend(directory, staged, program, name, warmup, samples, runs)
    return dict(probe_sha256=sha256(program.read_bytes()).hexdigest(), backends=results)
