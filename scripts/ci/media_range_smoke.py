"""Run four range suites plus optional MJPG; only --loopback may start a private HTTP server."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

from media_range_cases import BASE_CASES, CASES, CHECKS, LOOPBACK
from size_tools import media_range_imports

ROOT = Path(__file__).resolve().parents[2]


def verify_suite(suite, log):
    """A success count alone cannot distinguish missing fixtures from coverage."""
    if suite not in CHECKS or any(s in log for s in ('SKIP:', ' ... FAIL', 'FAILED', '(loopback only)', 'no tests found')):
        raise ValueError(f'Unexpected or skipped suite: {suite}')
    cases = CHECKS[suite]
    member = 'cgpui.tests-' + suite.replace('_', '-')
    if re.findall(r"Workspace building member '([^']+)'", log) != [member]:
        raise ValueError(f'Expected one {member} run')
    if log.count('test result') != 1 or re.findall(r'test result ok\. (\d+) passed; 0 failed;', log) != [str(len(cases))]:
        raise ValueError(f'Incomplete {member} result')
    passed = re.findall(r'^([\w-]+) \.\.\. ok \(', log, re.M)
    if sorted(passed) != sorted(cases):
        raise ValueError(f'Unexpected programs in {member}')
    lines = log.splitlines()
    running = [(i, line.strip()) for i, line in enumerate(lines) if line.lstrip().startswith('Running ')]
    for index, line in enumerate(lines):
        match = re.match(r'^([\w-]+) \.\.\. ok \(', line)
        if not match:
            continue
        name = match[1]
        # mcpp streams one executable's stdout, but buffers a multi-test
        # member's output after each status. Require adjacency in both forms.
        if len(cases) == 1 and running:
            if running != [(index - 2, f'Running bin/{name}')] or lines[index - 1] != cases[name]:
                raise ValueError(f'Wrong or missing streamed marker for {name}')
        elif index + 1 == len(lines) or lines[index + 1] != cases[name]:
            raise ValueError(f'Wrong or missing marker after {name}')
    for other, markers in CHECKS.items():
        for marker in markers.values():
            if lines.count(marker) != int(other == suite):
                raise ValueError(f'Wrong evidence count for {marker}')


def select_program(root, suite, name, rows, windows):
    """Resolve the actual test output directory, never glob old configurations."""
    if name not in CASES.get(suite, {}) or not isinstance(rows, list):
        raise ValueError('Expected a registered range test and a compiler database')
    root = root.resolve()
    source = root / 'tests' / suite / (name + '.cpp')
    if source.resolve() != source or not source.is_file():
        raise ValueError('Missing test source')
    try:
        matches = [r for r in rows if Path(r['file']).resolve() == source]
        if len(matches) != 1:
            raise ValueError(f'Expected one compile command for {name}')
        directory = Path(matches[0]['directory'])
        output = Path(matches[0]['output'])
    except (KeyError, TypeError) as exc:
        raise ValueError('Malformed compile command') from exc
    if directory.resolve() != directory or directory.parent.parent != root / 'target':
        raise ValueError('Output directory outside the mcpp target tree')
    member = 'tests-' + suite.replace('_', '-')
    if (output.resolve() != output or not output.is_relative_to(directory / 'obj' / ('cgpui_' + member)) or
            output.name != name + ('.obj' if windows else '.o') or not output.is_file() or not output.stat().st_size):
        raise ValueError('Unrelated or missing test object')
    binary = directory / 'bin' / member / (name + ('.exe' if windows else ''))
    if binary.resolve() != binary or not binary.is_file() or not binary.stat().st_size:
        raise ValueError('Missing or substituted test executable')
    return binary, matches[0]


def select_binary(root, suite, rows, windows):
    if suite not in LOOPBACK:
        raise ValueError('Expected one HTTP suite')
    name = 'http_' + LOOPBACK[suite] + '_loopback_test'
    return select_program(root, suite, name, rows, windows)[0]


def run(args, env):
    result = subprocess.run(args, cwd=ROOT, env=env, encoding='utf-8', errors='replace',
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    print(result.stdout, flush=True)
    result.check_returncode()
    return result.stdout


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--profile', choices=('dev', 'dev-lines', 'release'), default='release')
    parser.add_argument('--loopback', action='store_true', help='also test 127.0.0.1 via the native HTTP libraries')
    parser.add_argument('--audit-imports', action='store_true', help='check direct HTTP dependencies of range tests')
    parser.add_argument('--mjpeg', action='store_true', help='also build the indexed MJPG codec and HTTP adapter')
    parser.add_argument('--images', action='store_true', help='also run the separate local image and video consumer')
    args = parser.parse_args(argv)
    if sys.platform not in ('win32', 'linux', 'darwin'):
        parser.error('Expected a desktop media target')
    windows = sys.platform == 'win32'
    test = (['pwsh', '-NoProfile', '-File', 'scripts/dev/test.ps1'] if windows else ['bash', 'scripts/dev/test.sh'])
    env = {k: v for k, v in os.environ.items() if not k.startswith('CGPUI_') and k not in ('DISPLAY', 'WAYLAND_DISPLAY')}
    env['CGPUI_TEST_DISPLAY'] = 'session'
    programs = {}
    with TemporaryDirectory(prefix='cgpui-range-') as folder:
        temp = Path(folder).resolve()
        sync = temp / 'sync'
        run([sys.executable, '-B', 'scripts/dev/media_fixture.py', '--output', sync], env)
        if not (sync / 'sync.avi').is_file():
            raise ValueError('Missing local AVI fixture')
        selected = CASES if args.mjpeg else BASE_CASES
        if args.mjpeg:
            mjpeg = temp / 'mjpeg'
            run([sys.executable, '-B', 'scripts/dev/media_fixture.py', '--mjpeg', '--output', mjpeg], env)
            if not (mjpeg / 'sync-mjpeg.avi').is_file():
                raise ValueError('Missing local MJPG fixture')
        for suite in selected:
            db = temp / (suite + '.json')
            settings = {**env, 'MCPP_COMPILE_COMMANDS': str(db), 'CGPUI_MEDIA_FIXTURE': str(sync)}
            if suite == 'media_range_mjpeg':
                settings['CGPUI_MJPEG_FIXTURE'] = str(mjpeg)
            log = run([*test, '--profile', args.profile, '-p', 'tests/' + suite], settings)
            verify_suite(suite, log)
            if args.audit_imports or (args.loopback and suite in LOOPBACK):
                rows = json.loads(db.read_bytes())
            if args.audit_imports:
                for name in CASES[suite]:
                    binary, row = select_program(ROOT, suite, name, rows, windows)
                    programs[binary] = media_range_imports.inspect(binary, row, sys.platform, suite in LOOPBACK)
            if args.loopback and suite in LOOPBACK:
                binary = select_binary(ROOT, suite, rows, windows)
                script = 'scripts/ci/media_' + LOOPBACK[suite] + '_loopback.py'
                run([sys.executable, '-B', script, binary], env)
        if args.images:
            settings = {**env, 'MCPP_COMPILE_COMMANDS': str(temp / 'media_images.json')}
            log = run([*test, '--profile', args.profile, '-p', 'tests/media_images'], settings)
            verify_suite('media_images', log)
        if args.audit_imports:
            names = {name for cases in selected.values() for name in cases}
            report = media_range_imports.report(programs, sys.platform, args.profile, names, mjpeg=args.mjpeg)
            print(json.dumps(report, sort_keys=True))
    return 0


if __name__ == '__main__':
    sys.exit(main())
