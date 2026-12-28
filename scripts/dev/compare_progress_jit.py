"""H7: compare the installed Windows Clang REPL, H4 rebuild and H3 reload on Progress."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys

import preview_session  # Register private probes; never imported by the preview.
from preview_jit_probe import probe
from preview_jit_tool import _executable


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--backend', choices=('dx12', 'vulkan'), required=True)
    parser.add_argument('--jobs', type=int, default=2)
    parser.add_argument('--count', type=int, default=20, help='Even number of timed saves per path')
    parser.add_argument('--reload-control', action='store_true', help='Fresh host, H7 then H3, no H4 restarts')
    args = parser.parse_args(argv)
    exe = shutil.which('clang-repl')
    if sys.platform != 'win32' or not exe:
        parser.error('Requires Windows and a trusted installed clang-repl on PATH')
    try:
        version = subprocess.run([_executable(Path(exe)), '--version'], check=True, capture_output=True,
                                 text=True, timeout=10).stdout.strip()
        result = probe(Path(exe), args.backend, args.jobs, args.count, reload_control=args.reload_control)
    except (OSError, RuntimeError, ValueError, subprocess.SubprocessError) as error:
        # Do not print mcpp events (which may contain environment data).
        parser.exit(1, f'H7 failed: {error}\n')
    print(json.dumps(dict(result, tool=version), ensure_ascii=True, indent=2))


if __name__ == '__main__':
    main()
