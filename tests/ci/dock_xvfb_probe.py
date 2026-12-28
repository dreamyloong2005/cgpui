"""Opt-in Linux Dock XTEST probe. Never fall back to the session display."""
import argparse
from contextlib import contextmanager
from hashlib import sha256
import os
from pathlib import Path
import re
import secrets
import selectors
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/ci'))
from size_tools.build import parse_build
from size_tools.consumers import select_artifacts

TARGET = 'lab_dock_system'
SUCCESS = ('dock.system ok system=x11 backend=vulkan input=xvfb-xtest '
           'cancel=escape,focus-loss restore=reused redock=ok undo=ok physical=unverified')


def stage(tmp):
    # mcpp events can include the build environment. Never save or echo them.
    try:
        build = subprocess.run(['bash', 'scripts/dev/build.sh', '--profile', 'release', '-j', '1',
                                '-p', 'tests/dock', '--message-format', 'json'],
                               cwd=ROOT, timeout=1800, capture_output=True, check=True,
                               env=dict(os.environ, MCPP_COMPILE_COMMANDS=str(tmp / 'commands.json')))
        _, data = parse_build(build.stdout)
        binary = select_artifacts(data, ROOT / 'target', (TARGET,))[TARGET]
        cfg = data['configuration']
        directory = Path(cfg['outputDir']).resolve()
        if (cfg['triple'] != 'x86_64-pc-linux-gnu' or directory.parent != ROOT / 'target/x86_64-linux-gnu'
                or binary != directory / 'bin/tests-dock' / TARGET or not os.access(binary, os.X_OK)):
            raise ValueError
        payload = binary.read_bytes()
        exe = tmp / TARGET
        exe.write_bytes(payload)
        exe.chmod(0o700)
        return exe, sha256(payload).hexdigest()
    except (OSError, subprocess.SubprocessError, ValueError, KeyError, TypeError, AttributeError, RuntimeError):
        raise SystemExit('Could not build or verify the Linux Release lab_dock_system target') from None


def authority(tmp):
    # Xauthority uses big-endian length-prefixed fields. FamilyWild and an
    # empty display number scope the fresh cookie to the private authority file.
    path = tmp / 'Xauthority'
    with path.open('xb') as output:
        path.chmod(0o600)
        output.write(struct.pack('>H', 65535))
        for field in (b'', b'', b'MIT-MAGIC-COOKIE-1', secrets.token_bytes(16)):
            output.write(struct.pack('>H', len(field)) + field)
    return str(path)


def display_number(server):
    with selectors.DefaultSelector() as poller:
        poller.register(server.stdout, selectors.EVENT_READ)
        if not poller.select(timeout=10):
            raise TimeoutError('Private Xvfb did not become ready')
        # Xvfb writes the complete number and newline atomically to the pipe.
        message = os.read(server.stdout.fileno(), 32)
    if not re.fullmatch(rb'(?:0|[1-9][0-9]{0,4})\n', message) or int(message) > 65535:
        raise RuntimeError('Invalid private Xvfb display number')
    return f':{int(message)}'


@contextmanager
def private_display(tmp):
    env = {k: v for k, v in os.environ.items() if not k.startswith('CGPUI_')
           and k not in ('DISPLAY', 'XAUTHORITY', 'WAYLAND_DISPLAY', 'WAYLAND_SOCKET')}
    env['XAUTHORITY'] = authority(tmp)
    # On WSLg the filesystem socket directory is read-only. Bind only a high
    # numbered Linux abstract socket, never shadow the session's :0 display.
    requested = f':{30000 + secrets.randbelow(10000)}'
    if requested == os.environ.get('DISPLAY') or Path('/tmp/.X11-unix/X' + requested[1:]).exists():
        raise RuntimeError('Private Xvfb display conflicts with existing display')
    server = subprocess.Popen(['Xvfb', requested, '-displayfd', '1', '-screen', '0', '1920x1080x24',
                               '-nolisten', 'tcp', '-nolisten', 'unix', '-noreset', '-auth', env['XAUTHORITY']],
                              env=env, cwd=tmp, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE)
    try:
        display = display_number(server)
        if display != requested:
            raise RuntimeError('Unexpected private Xvfb display number')
        if server.poll() is not None:
            raise RuntimeError('Private Xvfb exited before launch')
        yield dict(env, DISPLAY=display, CGPUI_LINUX_BACKEND='x11', CGPUI_RENDERER='vulkan',
                   CGPUI_DOCK_XVFB_PID=str(server.pid))
        if server.poll() is not None:
            raise RuntimeError('Private Xvfb exited during the test')
    finally:
        server.stdout.close()
        if server.poll() is None:
            server.terminate()
        try:
            server.wait(timeout=3)
        except subprocess.TimeoutExpired:
            server.kill()
            server.wait(timeout=3)


def probe(tmp):
    exe, digest = stage(tmp)
    with private_display(tmp) as env:
        result = subprocess.run([exe, 'vulkan', 'x11'], env=env, cwd=tmp, timeout=60,
                                stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                encoding='utf-8', errors='replace')
    verdicts = [line for line in result.stdout.splitlines() if line.startswith('dock.system ')]
    if result.returncode or verdicts != [SUCCESS]:
        print(result.stdout, file=sys.stderr)
        raise RuntimeError(f'Dock XTEST probe failed (exit {result.returncode})')
    print(result.stdout.rstrip())
    print(f'Dock Xvfb: backend=vulkan input=XTEST physical=unverified sha256={digest}')


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--backend', choices=('vulkan',), default='vulkan')
    parser.parse_args(argv)
    if sys.platform != 'linux':
        parser.error('requires Linux')
    with TemporaryDirectory(prefix='cgpui-dock-xvfb-') as folder:
        probe(Path(folder).resolve())


if __name__ == '__main__':
    main()
