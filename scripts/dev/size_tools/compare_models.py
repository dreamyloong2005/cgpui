"""B2 Windows model-only preflight. Not a desktop or distribution size report.

python -B scripts/dev/size_tools/compare_models.py build/b2-first
"""
import argparse
from collections import Counter
import json
import os
from pathlib import Path, PureWindowsPath
import shutil
import statistics
import subprocess
import time

if __package__:
    from . import workspace
else:
    import workspace


def check_flags(profile, commands, ninja):
    expected = {'/MT', '/DNDEBUG', '/O1' if profile == 'ship-size' else '/O2'}
    if profile == 'ship-gw':
        expected.add('/Gw')
    if profile == 'ship-lto':
        expected.add('/GL')
    checked = {'/MT', '/MD', '/O1', '/O2', '/Od', '/DNDEBUG', '/GL', '/Gw'}
    # mcpp paths include the model directory and '..' segments. Retain
    # the module as well as the leaf: ui/table.cpp is not markdown/table.cpp.
    expected_files = Counter(unit for group in workspace.MODELS.values() for unit in group)
    actual = Counter('/'.join(PureWindowsPath(c['file']).parts[-2:]) for c in commands)
    if actual != expected_files:
        raise ValueError(f'{profile}: expected {expected_files.total()} model and test translation units; '
                         f'missing={sorted((expected_files - actual).elements())}, '
                         f'extra={sorted((actual - expected_files).elements())}')
    for c in commands:
        if checked.intersection(c['arguments']) != expected:
            raise ValueError(f"{profile}: unexpected compiler flags for {c['file']}")
    if ('/LTCG' in ninja.upper()) != (profile == 'ship-lto'):
        raise ValueError('unexpected link-time code generation setting')
    if ('/MAP' in ninja.upper()) != (profile != 'release'):
        raise ValueError('unexpected map flag')


def build(root, profile):
    output = root / 'evidence' / profile
    output.mkdir(parents=True)
    database = output / 'commands.json'
    command = ['pwsh', '-NoProfile', '-File', 'scripts/dev/build.ps1', '-j', '1',
               '--profile', profile, '--cache', 'local']
    for model in workspace.MODELS:
        command.extend(['-p', f'models/{model}'])
    env = dict(os.environ, MCPP_COMPILE_COMMANDS=str(database))
    print(' '.join(command), flush=True)
    with (output / 'build.log').open('xb') as log:
        subprocess.run(command, cwd=root, check=True, stdout=log, stderr=subprocess.STDOUT, env=env)
    commands = json.loads(database.read_text('utf-8-sig'))
    args = commands[0]['arguments']
    obj = Path(args[args.index('-o') + 1])
    target = next(p for p in obj.parents if (p / 'build.ninja').is_file())
    if not target.is_relative_to(root / 'target'):
        raise ValueError('expected an isolated target')
    ninja = Path(shutil.copyfile(target / 'build.ninja', output / 'build.ninja'))
    check_flags(profile, commands, ninja.read_text('utf-8'))
    for name in workspace.MODELS:
        exe = target / 'bin' / f'b2-{name}' / f'b2_{name}.exe'
        shutil.copyfile(exe, output / exe.name)
        if profile != 'release':
            shutil.copyfile(exe.with_suffix('.map'), output / exe.with_suffix('.map').name)


def observe(root):
    # Interleave runs after all builds. Run copied binaries with no mcpp-staged
    # sidecars. Timings include process startup, correctness checks and teardown.
    entries = []
    for name in workspace.MODELS:
        for profile in ('release', *workspace.PROFILES):
            exe = root / 'evidence' / profile / f'b2_{name}.exe'
            entries.append((exe, dict(model=name, profile=profile,
                                      size=exe.stat().st_size, process_ms=[])))
    for iteration in range(12):
        for exe, row in entries:
            start = time.perf_counter_ns()
            subprocess.run([str(exe)], cwd=exe.parent, check=True, timeout=60)
            if iteration:
                row['process_ms'].append((time.perf_counter_ns() - start) / 1e6)
        entries.reverse()
    for _, row in entries:
        row['median_ms'] = statistics.median(row['process_ms'])
        print(row['model'], row['profile'], row['size'], 'B', round(row['median_ms'], 2), 'ms')
    return [row for _, row in entries]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path, help='new directory; its parent must exist')
    dest = parser.parse_args().output.absolute()
    if any(os.environ.get(name) for name in ('CL', '_CL_', 'LINK', '_LINK_')):
        parser.error('remove compiler and linker environment overrides for the comparison')
    workspace.prepare(workspace.ROOT, dest, models=True)
    for profile in ('release', *workspace.PROFILES):
        build(dest, profile)
    (dest / 'evidence' / 'results.json').write_text(json.dumps(observe(dest), indent=2), 'utf-8')


if __name__ == '__main__':
    main()
