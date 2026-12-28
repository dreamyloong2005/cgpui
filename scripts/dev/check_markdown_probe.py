"""Run the C5 window and file probes from one mcpp bin/tests-markdown directory."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import sys

from markdown_probe_evidence import check


def environment(platform, renderer, surface):
    allowed = {'win32': ('dx12', 'vulkan'), 'linux': ('vulkan',), 'darwin': ('metal',)}
    if renderer not in allowed.get(platform, ()):
        raise ValueError(f'{renderer} is not a Markdown probe renderer on {platform}')
    env = dict(os.environ, CGPUI_RENDERER=renderer)
    if platform == 'linux':
        if surface not in ('x11', 'wayland'):
            raise ValueError('Linux requires --surface x11 or --surface wayland')
        env['CGPUI_LINUX_BACKEND'] = surface
    elif surface is not None:
        raise ValueError('--surface is only available on Linux')
    return env


def digest(path):
    with path.open('rb') as stream:
        return sha256(stream.read()).hexdigest()


def run(directory, renderer, surface, allow_software, output):
    env = environment(sys.platform, renderer, surface)
    suffix = '.exe' if sys.platform == 'win32' else ''
    programs = {key: directory / ('lab_markdown_' + key + suffix) for key in ('probe', 'roundtrip')}
    before = {key: digest(path) for key, path in programs.items()}
    output.mkdir()
    logs = {}
    for key, path in programs.items():
        # The factory reads the environment. The command-line argument is
        # independently checked against every observed frame by the program.
        log = output / (key + '.log')
        with log.open('xb') as stdout, (output / (key + '.stderr')).open('xb') as stderr:
            subprocess.run([str(path.resolve(strict=True)), renderer], env=env, stdout=stdout, stderr=stderr,
                           timeout=75, check=True)
        logs[key] = log.read_text(encoding='utf-8')
    if before != {key: digest(path) for key, path in programs.items()}:
        raise ValueError('Markdown binary changed during the paired replay')
    report = check(logs['probe'], logs['roundtrip'], renderer, allow_software)
    report.update(input='injected', requested_surface=surface, sha256=before)
    with (output / 'report.json').open('x', encoding='utf-8') as stream:
        json.dump(report, stream, indent=2)
    return report


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('--renderer', required=True, choices=('dx12', 'vulkan', 'metal'))
    parser.add_argument('--surface', choices=('x11', 'wayland'))
    parser.add_argument('--allow-software', action='store_true')
    parser.add_argument('--output', required=True, type=Path, help='New directory for transcripts and report')
    args = parser.parse_args(argv)
    try:
        report = run(args.directory, args.renderer, args.surface, args.allow_software, args.output)
    except (OSError, ValueError, subprocess.SubprocessError) as exc:
        print(f'Markdown replay failed ({args.output}): {exc}', file=sys.stderr)
        return 1
    print(json.dumps(report))
    return 0


if __name__ == '__main__':
    sys.exit(main())
