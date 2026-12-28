"""Opt-in native CLI test. Negative controls must fail, preserve evidence and fail again."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/dev'))
from preview_session import HOST, BACKENDS


def require(condition):
    if not condition:
        raise RuntimeError('Unexpected Progress replay evidence')


def run(system, backend, jobs, slider=False):
    def check(expected_code, *args):
        cp = subprocess.run([sys.executable, '-B', 'scripts/dev/preview_session.py',
                             '--system', system, '--backend', backend, '--jobs', str(jobs),
                             '--allow-capture', *args], cwd=ROOT, env=dict(os.environ, PYTHONIOENCODING='utf-8'),
                            stdout=subprocess.PIPE, encoding='utf-8', timeout=1900)
        require(cp.returncode == expected_code and cp.stdout.startswith('Preview report: '))
        path = Path(cp.stdout.splitlines()[0].removeprefix('Preview report: '))
        require(path.parent == ROOT / 'build/devtools/runs')
        data = json.loads((path / 'report.json').read_bytes())
        require(data['run_id'] == path.name and data['clean_exit'] and data['physical'] == 'unverified')
        require(data['steps'][3]['event']['sequence'] < data['steps'][4]['event']['sequence'])
        samples = [s['comparison'] for s in data['steps'] if 'comparison' in s]
        if slider:
            from preview_slider_replay_probe import check_slider
            check_slider(data, expected_code, require)
        else:
            reload = data['steps'][7]
            for receipt in data['steps'][8:10]:
                require(receipt['tree']['frame'] > reload['frames'][receipt['window']])
                require(receipt['tree']['revision'] == reload['revision'] == reload['id'])
        require(samples and all(s['checked'] > 0 and s['tolerance'] == 2 for s in samples))
        pngs = {p.name for p in path.glob('*.png')}
        view = (path / 'index.html').read_text(encoding='utf-8')
        if expected_code:
            require(data['failure'] == 'pixel-mismatch' and data['outcome'] == 'failed')
            require(data['steps'][-1]['id'] == 9 and samples[-1]['mismatched'] > 0)
            require(pngs == {'actual.png', 'expected.png', 'diff.png'} and all(p in view for p in pngs))
        else:
            require(data['outcome'] == 'passed' and not pngs and len(samples) == (1 if slider else 3))
            require(all(s['mismatched'] == 0 for s in samples))
        print(path.name, data['outcome'], data['failure'], data['build']['sha256'],
              [(s['mismatched'], s['checked'], s['encoding']) for s in samples], flush=True)
        return path, data

    def manifest(path):
        return {p.name: sha256(p.read_bytes()).hexdigest() for p in path.iterdir()}

    scenario, replay = ('--check-slider', '--retry-slider') if slider else ('--check-bar', '--retry-bar')
    _, good = check(0, scenario)
    first, failed = check(1, scenario, 'FF0000')
    original = manifest(first)
    new, retry = check(1, replay, first.name)
    require(first != new and not failed['retry_of'] and retry['retry_of']['run_id'] == first.name)
    require(manifest(first) == original and retry['retry_of']['report_sha256'] == original['report.json'])
    require(failed['recipe'] == retry['recipe'] and failed['group'] == retry['group'])
    require(failed['steps'][-1]['comparison'] == retry['steps'][-1]['comparison'])
    require(good['group']['device'] == failed['group']['device'])
    print('Verified initial failure and isolated retry:', first.name, new.name)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--system', required=True, choices=HOST.get(sys.platform, ()))
    parser.add_argument('--backend', required=True)
    parser.add_argument('--allow-capture', action='store_true', required=True)
    parser.add_argument('--slider', action='store_true', help='Test slider focus retirement instead of the bar')
    parser.add_argument('--jobs', type=int, default=1)
    options = parser.parse_args()
    if options.backend not in BACKENDS[options.system] or not 1 <= options.jobs <= 16:
        parser.error('Expected a supported backend and 1..16 jobs')
    run(options.system, options.backend, options.jobs, options.slider)
