"""Win32 T3: a UI Automation client drives only our own staged CG1 child."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/dev'))
from preview_session import Child, Client, stage
from preview_session_probe import expect


def uia(child, step):
    pid = child.pid
    if pid is None or step not in ('child', 'root', 'verify'):
        raise RuntimeError('Invalid UIA test step')
    shell = Path(os.environ['SystemRoot']) / 'System32/WindowsPowerShell/v1.0/powershell.exe'
    script = Path(__file__).resolve().with_name('preview_uia_client.ps1')
    result = subprocess.run([shell, '-NoProfile', '-NonInteractive', '-Mta', '-File', script],
                            input=f'{pid}\n{step}\n', cwd=child.cwd, timeout=20,
                            env=child.env, text=True, stdout=subprocess.PIPE, check=True)
    if result.stdout.strip() != f'UIA {step} ok':
        raise RuntimeError('Missing UIA verification')


def exercise(client, drive):
    def values(a, b):
        return {alias: int(expect(client, 'tree', alias, percent=n, revision=0).fields['frame'])
                for alias, n in [('a', a), ('b', b)]}

    frames = [values(25, 75)]
    for step, alias, a, b in [('child', 'b', 25, 61), ('root', 'a', 38, 61)]:
        drive(step)
        first = frames[-1][alias] + 1
        n = a if alias == 'a' else b
        expect(client, 'wait', alias, f'{first} {n}', percent=n, revision=0)
        current = values(a, b)
        if current[alias] < first:
            raise ValueError('No new frame for the UIA change')
        frames.append(current)
    drive('verify')
    values(38, 61)
    return frames


def probe(exe, tmp, backend):
    env = {k: v for k, v in os.environ.items() if not k.startswith('CGPUI_')}
    env['CGPUI_RENDERER'] = backend
    with Child([exe], cwd=tmp, env=env) as child:
        client = Client(child, 'win32', backend)
        adapter, software = client.device
        frames = exercise(client, lambda step: uia(child, step))
        child.finish()
    return dict(level='T3', system='win32', backend=backend, adapter=bytes.fromhex(adapter).decode(),
                software=software == '1', input='UIA.RangeValue', observed='UIA+CG1',
                frames=frames, physical='unverified', clean_exit=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--backend', choices=('dx12', 'vulkan'), required=True)
    args = parser.parse_args()
    if sys.platform != 'win32':
        parser.error('requires Windows')
    with TemporaryDirectory(prefix='cgpui-uia-') as folder:
        # The Windows temp directory can contain an 8.3 alias; the UIA client
        # compares the full image path to its canonical working directory.
        work = Path(folder).resolve(strict=True)
        binary, build = stage(work, 1)
        print(json.dumps(dict(build=build, **probe(binary, work, args.backend))))
