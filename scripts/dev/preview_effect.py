"""Build and watch one trusted Slang effect or run its save probe on Linux or macOS."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

from preview_build import TRIPLES

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/ci'))
from size_tools.build import parse_build
from size_tools.consumers import select_artifacts

LINUX = ('x11', 'wayland')
SYSTEMS = {'linux': (*LINUX, 'both'), 'darwin': ('cocoa',)}


def binary(probe, jobs):
    member, owner, name = (('tests/devtools', 'tests-devtools', 'lab_shader_probe') if probe else
                           ('examples/inspector', 'inspector', 'lab_inspector'))
    command = ['bash', 'scripts/dev/build.sh', '--release', '-p', member, '-j', str(jobs),
               '--message-format', 'json']
    # Both build events and diagnostics may include private launch settings. Do not echo either.
    try:
        with TemporaryDirectory() as tmp:
            env = dict(os.environ, MCPP_COMPILE_COMMANDS=str(Path(tmp) / 'commands.json'))
            result = subprocess.run(command, cwd=ROOT, env=env, capture_output=True, check=True, timeout=1800)
        _, data = parse_build(result.stdout)
        target = ROOT / 'target'
        exe = select_artifacts(data, target, (name,))[name]
        config = data['configuration']
        directory = Path(config['outputDir']).resolve()
        if (not re.fullmatch(TRIPLES[sys.platform], config['triple']) or directory.parent.parent != target.resolve()
                or (sys.platform == 'linux' and directory.parent != target / 'x86_64-linux-gnu')
                or not re.fullmatch('[0-9a-f]{16}', directory.name)
                or exe != directory / 'bin' / owner / name or not os.access(exe, os.X_OK)):
            raise ValueError('Unexpected release output')
        return exe
    except (OSError, subprocess.SubprocessError, ValueError, KeyError, TypeError, AttributeError, RuntimeError):
        raise SystemExit(f'Could not build or verify {name}. Check the Release build of {member}.') from None


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--system', required=True, choices=SYSTEMS.get(sys.platform, ()))
    parser.add_argument('--target', choices=('metal', 'vulkan'), help='Single-backend v2 (automatic on Cocoa)')
    parser.add_argument('--probe', action='store_true', help='Run saves in a temporary fixture, not a user file')
    parser.add_argument('--measure', action='store_true', help='Collect 50 save-to-present samples per system')
    parser.add_argument('--jobs', type=int, default=2, help='Parallel build jobs (1-16, default: 2)')
    parser.add_argument('--source', type=Path, help='Trusted .slang file (preview only)')
    parser.add_argument('--live', type=Path, help='Optional live configuration (preview only)')
    args = parser.parse_args(argv)
    backend = 'metal' if args.system == 'cocoa' else 'vulkan'
    if args.target and args.target != backend:
        parser.error('The effect target must match the native renderer')
    if not 1 <= args.jobs <= 16:
        parser.error('--jobs must be between 1 and 16')
    if args.probe:
        if args.source or args.live:
            parser.error('--probe cannot use --source or --live')
    else:
        if args.measure or args.system == 'both':
            parser.error('--measure and --system both require --probe')
        source = (args.source or ROOT / 'examples/component_lab/effects/progress.slang').resolve()
        if not source.is_file() or source.suffix != '.slang':
            parser.error('Expected a .slang source file')
        live = args.live.resolve() if args.live else None
        if live and live.exists() and not live.is_file():
            parser.error('Expected a live configuration file')

    exe = binary(args.probe, args.jobs)
    for system in LINUX if args.system == 'both' else (args.system,):
        env = {k: v for k, v in os.environ.items() if not k.startswith('CGPUI_')}
        if system in LINUX:
            env.update(CGPUI_LINUX_BACKEND=system, CGPUI_RENDERER=backend)
        if args.probe:
            command = ['tests/ci/live_effect_probe.py', str(exe), backend, '--system', system]
            if args.measure:
                command.append('--measure')
        else:
            command = ['scripts/dev/watch_effect.py', str(source), '--inspector', str(exe)]
            if live:
                command.extend(['--live', str(live)])
        if args.target or backend == 'metal':
            command.extend(['--target', backend])
        result = subprocess.run([sys.executable, '-B', *command], cwd=ROOT, env=env)
        if result.returncode:
            return result.returncode
    return 0


if __name__ == '__main__':
    sys.exit(main())
