"""Launch isolated image probes. Preserve raw output even on an incomplete run."""
from hashlib import sha256
import os
from pathlib import Path
import subprocess
import time

from .studio_links import NAMES
from .svg_launch import Launch
from .svg_pairs import VARIANTS, summarize
from .svg_targets import PROBES, STUDIO
from .svg_trace import parse, readback


def execute(binary, log, args, extra=None, timeout=60, launch=None):
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith('CGPUI_')}
    env.update(extra or {})
    with log.with_suffix('.err').open('xb') as err, log.open('xb') as out:
        start = time.perf_counter_ns()
        if launch:
            launch.begin()
        result = subprocess.run([binary, *args], cwd=binary.parent, env=env,
                                stdout=out, stderr=err, timeout=timeout)
        if launch:
            launch.end()
        elapsed = time.perf_counter_ns() - start
    if result.returncode:
        raise ValueError(f'{binary.name} exited with {result.returncode}: see {log}')
    return elapsed


def sequence(short):
    for mode, count in [('start', 2 if short else 30), ('steady', 2 if short else 5)]:
        for pair in range(1, count + 1):
            for variant in VARIANTS if pair % 2 else reversed(VARIANTS):
                yield mode, pair, variant


def measure(root, backend, short, check_session):
    warmup, samples = (12, 60) if short else (120, 1200)
    result = dict(warmup=warmup, workloads={})
    folder = root / backend
    folder.mkdir()
    # Compare full captures within this backend, never across different backends.
    for workload, program in PROBES.items():
        for variant in VARIANTS:
            exe = root / variant / (program + '.exe')
            log = folder / f'{workload}-{variant}-pixels.txt'
            raw = log.with_suffix('.pixels')
            check_session()
            execute(exe, log, [backend, 'pixels', raw])
            check_session()
            device, _ = parse(log.read_bytes(), workload, backend, 'pixels')
            if result.setdefault('device', device) != device:
                raise ValueError('Changed capture adapter or viewport')
            capture = readback(raw, device)
            if result.setdefault('capture', capture) != capture:
                raise ValueError('Pixel mismatch between bitmap/SVG or Release/archive')
    for workload, program in PROBES.items():
        runs = []
        for mode, pair, variant in sequence(short):
            exe = root / variant / (program + '.exe')
            log = folder / f'{workload}-{mode}-{pair:02d}-{variant}.txt'
            args = [backend, mode]
            if mode == 'steady':
                print(backend, workload, mode, pair, variant, flush=True)
                args.append(str(1 + warmup + samples))
            launch = Launch() if mode == 'start' else None
            check_session()
            elapsed = execute(exe, log, args, timeout=180, launch=launch)
            check_session()
            raw, extra = launch.decode(log.read_bytes()) if launch else (log.read_bytes(), {})
            device, values = parse(raw, workload, backend, mode, warmup, samples)
            if device != result['device']:
                raise ValueError(f'Changed adapter or viewport during {log.name}')
            runs.append(dict(mode=mode, variant=variant, pair=pair, elapsed_ns=elapsed,
                             trace=log.name, **extra, **values))
        stats = summarize(runs)
        stats['runs'] = [{k: v for k, v in row.items() if not isinstance(v, list)} for row in runs]
        result['workloads'][workload] = stats
    return result


def fixture_files(keys):
    inputs = {}
    for key in keys:
        path = Path(os.environ.get(key, ''))
        if not path.is_absolute() or not path.is_file():
            raise ValueError(f'Studio requires absolute {key}')
        inputs[key] = str(path)
    return inputs


def fixtures():
    if os.environ.get('CGPUI_TEST_AUDIO') != '1':
        raise ValueError('Studio requires opt-in CGPUI_TEST_AUDIO=1')
    inputs = fixture_files(('CGPUI_PDFIUM', 'CGPUI_PDF_FIXTURE', 'CGPUI_MEDIA_FILE'))
    return dict(inputs, CGPUI_TEST_AUDIO='1')


def studio_runs(root, backend, inputs, device, system='win32', variants=VARIANTS, *, run=None):
    if run is None:
        run = execute
    windows = system == 'win32'
    if not windows:
        from .studio_elf_runtime import media_skipped
        inputs = {k: v for k, v in inputs.items() if k in ('CGPUI_PDFIUM', 'CGPUI_PDF_FIXTURE')}
    suffix = '.exe' if windows else ''
    names = [n for n in NAMES if windows or n != 'lab_media']
    logs = root / (backend if windows else system) / 'studio'
    logs.mkdir()
    results = {}
    for variant in variants:
        for name in (*names, STUDIO):
            log = logs / f'{variant}-{name}.txt'
            env = dict(inputs, CGPUI_RENDERER=backend)
            if not windows:
                env['CGPUI_LINUX_BACKEND'] = system
            args = [backend, '--system', system] if name == STUDIO else []
            if not args:
                env['CGPUI_EXIT_AFTER_FIRST_FRAME'] = '1'
            run(root / variant / (name + suffix), log, args, env, timeout=90)
            if name == STUDIO:
                text = log.read_text('utf-8')
                media_ok = 'media=resumed muted=1' in text if windows else media_skipped(text)
                adapter = f"{device['adapter']} software={int(device['software'])} system={system}"
                if not media_ok or not all(token in text for token in ('studio input=injected physical=unverified',
                           'budget=ok', 'idle_uploads=0', adapter + f" scale={device['scale']:g} ")):
                    raise ValueError(f'Incomplete Studio probe: {log}')
        results[variant] = dict(smoke=names, probe=log.name)
    return results


def check_programs(folder, metadata):
    for name, entries in metadata['programs'].items():
        for variant in VARIANTS:
            payload = (folder / variant / (name + '.exe')).read_bytes()
            if sha256(payload).hexdigest() != entries[variant]['exe_sha256']:
                raise ValueError(f'Changed staged program: {variant}/{name}')
