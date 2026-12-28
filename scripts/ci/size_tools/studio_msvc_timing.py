"""Balanced Windows profile rotations. Probe timestamps are not physical display times."""
from statistics import median

from windows_session import session

from . import studio_msvc_runtime as runtime, studio_timing, svg_native, windows
from .studio_msvc_files import digest
from .studio_msvc_matrix import check_files
from .studio_msvc_source import PROFILES
from .svg_launch import Launch
from .svg_targets import PROBES, STUDIO

SAMPLES = {'quick': 4, 'full': 32}


def _image(exe, log, workload, device):
    counter = Launch()
    backend = device['backend']
    elapsed = svg_native.execute(exe, log, [backend, 'start'], launch=counter)
    raw, stamps = counter.decode(log.read_bytes())
    actual, trace = svg_native.parse(raw, workload, backend, 'start')
    if actual != device or not trace['first_present_ns'] <= stamps['launch_to_present_ns'] <= elapsed:
        raise ValueError('Changed image device or invalid QPC interval')
    return dict(**stamps, **trace, elapsed_ns=elapsed)


def _scenario(exe, log, inputs, device):
    backend = device['backend']
    env = dict(inputs, CGPUI_RENDERER=backend)
    svg_native.execute(exe, log, [backend, '--system', 'win32'], env, timeout=90)
    text = log.read_text('utf8')
    return dict(scenario=runtime.probe(text, device), **studio_timing.stages(text))


def _stats(programs, runs, metrics):
    variants = {name: dict(sha256=sha) for name, (_, sha) in programs.items()}
    review = []
    for metric in metrics:
        stats, flagged = studio_timing.summarize(programs, runs, metric, metric.rsplit('_', 1)[-1])
        baseline = {r['round']: r[metric] for r in runs if r['variant'] == 'release' and r['round']}
        for name, values in stats.items():
            changes = [r[metric] - baseline[r['round']] for r in runs if r['variant'] == name and r['round']]
            variants[name][metric] = dict(values, paired_median_delta=median(changes),
                                          lower=sum(v < 0 for v in changes), equal=changes.count(0),
                                          higher=sum(v > 0 for v in changes))
        review.extend(f'{name}.{metric}' for name in flagged)
    return dict(runs=runs, variants=variants, review=review)


def measure(root, programs, playback, mode):
    if mode not in SAMPLES or set(playback['cases']) != {'dx12', 'vulkan'}:
        raise ValueError('Expected a complete DX12/Vulkan comparison')
    desktop, host = session(), windows.devices()
    if (desktop['remote'] or desktop['session'] != 'unlocked' or desktop['ac_line'] != 1
            or not all(host.get(k) for k in ('video_controllers', 'power_scheme', 'cpu_model'))):
        raise ValueError('Timing requires a known, unlocked local AC-powered Windows desktop')
    check_files(root, programs, modes=PROFILES)
    inputs = svg_native.fixtures()

    def stable():
        if desktop != session() or runtime.hashes(inputs) != playback['fixture_sha256']:
            raise ValueError('Changed session, power or Studio inputs')

    samples = SAMPLES[mode]
    result = dict(cases={}, host=host | desktop, samples=samples, warmup=1, short_run=mode == 'quick',
                  baseline='release', physical_input=False, cold_cache=False, release_accepted=False)
    for backend, case in playback['cases'].items():
        device = case['device']
        if device['backend'] != backend or device['software'] or not device['luid']:
            raise ValueError('Expected hardware image reference')
        trials = result['cases'][backend] = {}
        for workload, program in {**PROBES, 'studio': STUDIO}.items():
            print('Timing', backend, workload, samples, 'rounds', flush=True)
            name = program + '.exe'
            paths = {p: (root / p / name, programs[program][p]['exe_sha256']) for p in PROFILES}
            folder = root / backend / ('timing-' + workload)

            def run(exe, expected, log):
                stable()
                if digest(exe) != expected:
                    raise ValueError('Changed timing executable before launch')
                row = (_scenario(exe, log, inputs, device) if workload == 'studio' else
                       _image(exe, log, workload, device))
                stable()
                if log.with_suffix('.err').stat().st_size or digest(exe) != expected:
                    raise ValueError('Runtime diagnostics or changed timing executable')
                return dict(log=log.name, **row)

            runs = studio_timing.interleave(paths, folder, samples, name, run)
            metrics = studio_timing.METRICS if workload == 'studio' else ('launch_to_present_ns',)
            trials[workload] = _stats(paths, runs, metrics)
        if host != windows.devices():
            raise ValueError('Changed Windows timing host configuration')
    check_files(root, programs, modes=PROFILES)
    return result
