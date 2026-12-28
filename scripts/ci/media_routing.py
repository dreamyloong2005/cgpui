"""Linux CI: verify server routing, loss and notifications, not physical hotplug."""
import argparse
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from media_private_pulse import child, expect, server
import media_watch
from size_tools.build import ROOT, parse_build
from size_tools.consumers import select_artifacts


def probes(profile):
    result = subprocess.run(['bash', 'scripts/dev/build.sh', '--profile', profile, '-j', '2',
                             '-p', 'tests/media_player', '--message-format', 'json'],
                            cwd=ROOT, check=True, stdout=subprocess.PIPE, timeout=3600)
    _, build = parse_build(result.stdout)
    names = ('lab_media_route', 'lab_media_watch', 'lab_media_picker')
    return select_artifacts(build, ROOT / 'target', names, profile=profile)


def check_route(control, expected, removed=False):
    sinks = [line.split() for line in control('list', 'short', 'sinks').splitlines()]
    inputs = [line.split() for line in control('list', 'short', 'sink-inputs').splitlines()]
    if any(len(row) < 2 or not row[0].isdecimal() for row in sinks + inputs):
        raise ValueError('Malformed private sink or stream inventory')
    names = ['cgpui_a'] if removed else ['cgpui_a', 'cgpui_b']
    if len(sinks) != len(names) or sorted(row[1] for row in sinks) != names:
        raise ValueError('Unexpected private sink inventory')
    routes = {row[0]: row[1] for row in sinks}
    if len(routes) != len(names) or len(inputs) != 1 or routes.get(inputs[0][1]) != expected:
        raise ValueError(f'Expected exactly one stream on {expected}')
    print('route.server', expected, flush=True)


def exercise(exe, fixture, module_dir, paused=False):
    with server(module_dir) as (env, control, module, _):
        env.update(CGPUI_TEST_PRIVATE_PULSE='1', CGPUI_MEDIA_FIXTURE=str(fixture))
        command = [exe, '--paused'] if paused else [exe]
        with child(command, env, stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0) as player:
            def advance():
                if player.stdin.write(b'next\n') != 5:
                    raise RuntimeError('Could not advance route probe')

            expect(player, 'route.ready a')
            check_route(control, 'cgpui_a')
            advance()
            expect(player, 'route.paused b' if paused else 'route.ready b')
            check_route(control, 'cgpui_b')
            control('unload-module', module)
            if paused:
                advance()
            expect(player, 'route.ready recovered')
            check_route(control, 'cgpui_a', removed=True)
            advance()
            expect(player, 'route.ok virtual=1 hotplug=untested')
            if player.wait(timeout=5) or control('list', 'short', 'sink-inputs'):
                raise RuntimeError('Player failed or retained a stream')


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--profile', choices=('dev-lines', 'release'), default='dev-lines')
    parser.add_argument('--module-dir', type=Path, help='For a locally unpacked PulseAudio runtime')
    args = parser.parse_args()
    if not sys.platform.startswith('linux'):
        parser.error('Linux required')
    binaries = probes(args.profile)
    with TemporaryDirectory(prefix='cgpui-route-') as folder:
        fixture = Path(folder).resolve() / 'sync'
        subprocess.run([sys.executable, '-B', 'scripts/dev/media_fixture.py', '--output', fixture],
                       cwd=ROOT, check=True, timeout=30)
        exercise(binaries['lab_media_route'], fixture, args.module_dir)
        exercise(binaries['lab_media_route'], fixture, args.module_dir, paused=True)
        media_watch.exercise_picker(binaries['lab_media_picker'], fixture, args.module_dir, check_route)
    media_watch.exercise(binaries['lab_media_watch'], args.module_dir)


if __name__ == '__main__':
    main()
