"""Resolve the Release Progress executable only from a fresh mcpp result."""
import os
from pathlib import Path
import re
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'ci'))
from size_tools.build import parse_build
from size_tools.consumers import select_artifacts

TRIPLES = {'win32': 'x86_64-pc-windows-msvc', 'linux': 'x86_64-pc-linux-gnu',
           'darwin': r'(?:aarch64|arm64)-apple-(?:darwin|macos(?:\d+(?:\.\d+)*)?)'}


def build_preview(root, tmp, jobs):
    windows = sys.platform == 'win32'
    wrapper = ['pwsh', '-NoProfile', '-File', 'scripts/dev/build.ps1'] if windows else ['bash', 'scripts/dev/build.sh']
    # Events may contain the build environment. Never log or archive them.
    build = subprocess.run([*wrapper, '--release', '-p', 'examples/inspector', '-j', str(jobs),
                            '--message-format', 'json'], cwd=root, timeout=1800, capture_output=True,
                           env=dict(os.environ, MCPP_COMPILE_COMMANDS=str(tmp / 'commands.json')), check=True)
    version, data = parse_build(build.stdout)
    path = select_artifacts(data, root / 'target', ('lab_preview',))['lab_preview']
    config = data['configuration']
    directory = Path(config['outputDir']).resolve()
    expected = directory / 'bin/inspector' / ('lab_preview.exe' if windows else 'lab_preview')
    if not re.fullmatch(TRIPLES[sys.platform], config['triple']) or path != expected or not os.access(path, os.X_OK):
        raise ValueError('Wrong target')
    return directory, path, dict(mcpp=version, triple=config['triple'])
