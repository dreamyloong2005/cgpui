"""Opt-in native CG1 test: reload, reject, restore, then isolate a failed assertion and retry."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import sys

from preview_replay_probe import BACKENDS, HOST, ROOT, require
from preview_rollback_audit import COMMON, check_control, check_identity, check_trio


def check(data, expected_code):
    group, steps = data['group'], data['steps']
    require(data['protocol'] == 'CG1' and data['tier'] == 'T2' and data['input'] == 'TestContext')
    require(data['clean_exit'] is True and 'interruption' not in data)
    require(data['output'] == 'state-only' and data['physical'] == 'unverified')
    check_identity(data, expected_code)
    require((data['outcome'], data['failure']) == (('failed', 'step-mismatch') if expected_code else ('passed', None)))
    require(len(steps) == (11 if expected_code else 22))
    observations = {2: ('a', 25), 3: ('b', 75), 4: ('b', 25), 5: ('a', 75),
                    9: ('a', 75), 10: ('b', 25), 11: ('a', 70), 12: ('a', 75), 13: ('b', 30), 14: ('b', 25),
                    16: ('a', 75), 17: ('b', 25), 18: ('a', 25), 19: ('a', 75), 20: ('b', 75), 21: ('b', 25)}
    frames = {'a': 1, 'b': 1}
    sequence = 0
    for i, step in enumerate(steps, 1):
        require(type(step['id']) is int and step['id'] == i and 'comparison' not in step)
        require(step['status'] == ('rejected' if i == 8 else 'ok'))
        revision = 0 if i < 6 else 6 if i < 15 else 15
        if i not in observations:
            check_control(i, step, revision, frames)
            continue
        w, percent = observations[i]
        act = i not in (2, 3, 9, 10, 16, 17)
        require(step['window'] == w and step['verb'] == ('act' if act else 'tree'))
        fields = COMMON | {'tree'}
        if act:
            fields.update(('event', 'key', 'direction'))
            if i >= 11:
                fields.add('expected_percent')
        require(step.keys() == fields)
        tree = step['tree']
        require(tree.keys() == {'frame', 'revision', 'percent', 'focused', 'viewport', 'dpi', 'root', 'bar', 'slider'})
        require(all(type(tree[k]) is int for k in ('frame', 'revision', 'percent', 'root')))
        require(tree['revision'] == revision and tree['percent'] == percent and tree['focused'] is (i > 3))
        require(type(tree['dpi']) is float and group[w] == dict(viewport=tree['viewport'], dpi=tree['dpi']))
        require(tree['bar'] == [150, 96, 100, 20] and tree['root'] == 0)
        require(frames[w] + int(act) <= tree['frame'] < 2**64)
        frames[w] = tree['frame']
        require(tree['slider'] == ([136, 158, 128, 24] if revision == 6 else [100, 148, 200, 24]))
        if act:
            event = step['event']
            require(event.keys() == {'sequence', 'kind', 'target', 'consumed', 'cancelled'})
            require(step['key'] == event['target'] == 'demo/slider' and event['kind'] == 'keyboard_key')
            require(event['consumed'] is True and event['cancelled'] is False)
            require(type(event['sequence']) is int and sequence < event['sequence'] < 2**64)
            sequence = event['sequence']
            require(step['direction'] == ('left' if i in (4, 11, 14, 18, 21) else 'right'))
            if i >= 11:
                expected = step['expected_percent']
                require(type(expected) is int and expected == (25 if expected_code else percent))


def run(system, backend, jobs):
    def attempt(code, *args):
        cp = subprocess.run([sys.executable, '-B', 'scripts/dev/preview_session.py', '--system', system,
                             '--backend', backend, '--jobs', str(jobs), *args], cwd=ROOT, timeout=1900,
                            env=dict(os.environ, PYTHONIOENCODING='utf-8'), stdout=subprocess.PIPE, encoding='utf-8')
        require(cp.returncode == code and cp.stdout.startswith('Preview report: '))
        path = Path(cp.stdout.splitlines()[0].removeprefix('Preview report: '))
        require(path.parent == ROOT / 'build/devtools/runs' and path.resolve(strict=True) == path)
        require({p.name for p in path.iterdir()} == {'report.json', 'index.html'})
        require('<img' not in (path / 'index.html').read_text(encoding='utf-8'))
        data = json.loads((path / 'report.json').read_bytes())
        require(data['run_id'] == path.name)
        require(data['recipe']['system'] == system and data['recipe']['backend'] == backend)
        check(data, code)
        print(path.name, data['outcome'], data['failure'], data['build']['sha256'], flush=True)
        return path, data

    def manifest(path):
        return {p.name: sha256(p.read_bytes()).hexdigest() for p in path.iterdir()}

    normal, good = attempt(0, '--check-rollback')
    first, failed = attempt(1, '--check-rollback', '50')
    original = manifest(first)
    new, retry = attempt(1, '--retry-rollback', first.name)
    require(len({normal, first, new}) == 3 and manifest(first) == original)
    check_trio(good, failed, retry, original['report.json'])
    print('Verified rollback, failure and isolated state-only retry:', first.name, new.name)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--system', required=True, choices=HOST.get(sys.platform, ()))
    parser.add_argument('--backend', required=True)
    parser.add_argument('--jobs', type=int, default=1)
    options = parser.parse_args(argv)
    if options.backend not in BACKENDS[options.system] or not 1 <= options.jobs <= 16:
        parser.error('Expected a supported backend and 1..16 jobs')
    run(options.system, options.backend, options.jobs)


if __name__ == '__main__':
    main()
