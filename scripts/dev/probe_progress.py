"""Run the native Progress observation, capture and live/effect checks, serially."""
import argparse
from datetime import datetime, timezone
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / 'tests/ci'), str(ROOT / 'scripts/ci')]
from progress_report import audit
from size_tools.build import parse_build
from size_tools.consumers import select_artifacts

SYSTEMS = {'win32': ('win32',), 'linux': ('x11', 'wayland', 'both'), 'darwin': ('cocoa',)}
TRIPLES = {'win32': 'x86_64-pc-windows-msvc', 'linux': 'x86_64-pc-linux-gnu',
           'darwin': r'(?:aarch64|arm64)-apple-(?:darwin|macos(?:\d+(?:\.\d+)*)?)'}
OWNERS = {'lab_observation_probe': 'tests-ui-testing', 'lab_capture_probe': 'tests-ui-testing',
          'lab_live_probe': 'tests-devtools', 'lab_effect_probe': 'tests-devtools'}


def binaries(jobs, basic, tmp):
    # mcpp build events can include the environment; never print or save them.
    windows = sys.platform == 'win32'
    wrapper = ['pwsh', '-NoProfile', '-File', 'scripts/dev/build.ps1'] if windows else ['bash', 'scripts/dev/build.sh']
    result = subprocess.run([*wrapper, '--release', '-p', 'tests/ui-testing', '-p', 'tests/devtools',
                             '-j', str(jobs), '--message-format', 'json'], cwd=ROOT, check=True,
                            env=dict(os.environ, MCPP_COMPILE_COMMANDS=str(tmp / 'commands.json')),
                            capture_output=True, timeout=1800)
    version, data = parse_build(result.stdout)
    names = [name for name in OWNERS if not basic or name != 'lab_effect_probe']
    selected = select_artifacts(data, ROOT / 'target', names)
    config = data['configuration']
    directory = Path(config['outputDir']).resolve()
    if not re.fullmatch(TRIPLES[sys.platform], config['triple']):
        raise ValueError('Unexpected target')
    staged = {}
    hashes = {}
    for name, path in selected.items():
        expected = directory / 'bin' / OWNERS[name] / (name + ('.exe' if windows else ''))
        if path != expected or not os.access(path, os.X_OK):
            raise ValueError('Unexpected probe binary')
        # Run private copies: another build must not change later probes in the matrix.
        payload = path.read_bytes()
        staged[name] = tmp / path.name
        staged[name].write_bytes(payload)
        staged[name].chmod(0o700)
        hashes[name] = sha256(payload).hexdigest()
    return staged, dict(mcpp=version, triple=config['triple'], profile=config['profile'], sha256=hashes)


def run(exes, tmp, system, backend, effect, measure_live):
    env = {k: v for k, v in os.environ.items() if not k.startswith('CGPUI_')}
    if system in ('x11', 'wayland'):
        env['CGPUI_LINUX_BACKEND'] = system
    if backend != 'metal':
        env['CGPUI_RENDERER'] = backend
    cases = [('observation', 'lab_observation_probe'), ('capture', 'lab_capture_probe'), ('live', 'lab_live_probe')]
    if effect:
        cases.extend([('effect', 'lab_effect_probe', effect), ('combined', 'lab_live_probe', '--effect', effect)])
    reports = []
    for case, name, *args in cases:
        print(system, backend, case, flush=True)
        measure = measure_live and case == 'live'
        if measure:
            args = ['--measure']
        try:
            result = subprocess.run([exes[name], backend, *args], cwd=tmp, env=env, timeout=40,
                                    capture_output=True, check=True)
        except subprocess.CalledProcessError as exc:
            raise SystemExit(f'{system}/{backend}/{case}: exit {exc.returncode}, '
                             f'{len(exc.stdout.splitlines())} output lines, '
                             f'{len(exc.stderr.splitlines())} diagnostics') from None
        except subprocess.TimeoutExpired:
            raise SystemExit(f'{system}/{backend}/{case}: no completion in 40 seconds') from None
        report = audit(case, system, backend, result.stdout.decode(), result.stderr.decode(errors='replace'), measure)
        if measure:
            timing = report['timing']
            print(f"H1 save: P50 {timing['p50_us']/1000:.3f} ms, P95 {timing['p95_us']/1000:.3f} ms")
        if reports and any(report[k] != reports[0][k] for k in ('adapter', 'software')):
            raise ValueError('Adapter changed between probes')
        reports.append(report)
    return reports


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--system', required=True, choices=SYSTEMS.get(sys.platform, ()))
    parser.add_argument('--basic', action='store_true', help='Only observation, capture and H1; no Slang required')
    parser.add_argument('--target', choices=('dx12', 'vulkan', 'metal'),
                        help='Build a single-target S1 package and test only this renderer')
    parser.add_argument('--measure-live', action='store_true', help='Time 50 H1 saves without shader compilation')
    parser.add_argument('--jobs', type=int, default=2)
    args = parser.parse_args(argv)
    if not 1 <= args.jobs <= 16:
        parser.error('--jobs must be between 1 and 16')
    systems = ('x11', 'wayland') if args.system == 'both' else (args.system,)
    backends = {'win32': ('dx12', 'vulkan'), 'cocoa': ('metal',)}.get(args.system, ('vulkan',))
    if args.target and (args.basic or args.target not in backends):
        parser.error('--target requires full checks on a compatible native renderer')
    if args.target:
        backends = (args.target,)
    selected = 'metal' if args.system == 'cocoa' else args.target
    runs = ROOT / 'build/devtools/runs'
    runs.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix='cgpui-progress-', dir=runs) as folder:
        tmp = Path(folder)
        try:
            exes, metadata = binaries(args.jobs, args.basic, tmp)
        except (OSError, subprocess.SubprocessError, ValueError, KeyError, TypeError, AttributeError, RuntimeError):
            raise SystemExit('Build failed or unverified. Check Release tests/ui-testing and tests/devtools.') from None
        effect = None
        if not args.basic:
            effect = tmp / 'progress.cgeffect'
            target = ['--target', selected] if selected else []
            subprocess.run([sys.executable, '-B', 'scripts/dev/pack_effect.py',
                            'examples/component_lab/effects/progress.slang', *target, '-o', effect],
                           cwd=ROOT, stdout=subprocess.DEVNULL, check=True, timeout=120)
            metadata['sha256'][effect.name] = sha256(effect.read_bytes()).hexdigest()
        reports = []
        for system in systems:
            for backend in backends:
                reports.extend(run(exes, tmp, system, backend, effect, args.measure_live))

    stamp = datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S.%fZ')
    folder = runs / f'{stamp}-progress-{args.system}'
    folder.mkdir()
    with (folder / 'report.json').open('x', encoding='utf-8') as stream:
        json.dump(dict(**metadata, basic=args.basic, requested_target=None if args.basic else selected or 'dual',
                       measure_live=args.measure_live, checks=reports), stream, indent=2)
    print('Validated Progress checkpoints:', folder)
    return 0


if __name__ == '__main__':
    sys.exit(main())
