"""Run the H2 visible-window comparison on a trusted, already built lab_shader_probe."""
import argparse
from hashlib import file_digest
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from live_effect_comparison import Comparison
from live_effect_package import package_evidence
from live_effect_probe import run
from live_effect_report import BACKENDS


def digest(path):
    with path.open('rb') as stream:
        return file_digest(stream, 'sha256').hexdigest()


def cases(system):
    for backend in BACKENDS[system]:
        targets = ('metal',) if backend == 'metal' else ('dual', backend)
        for target in targets:
            yield backend, target, 'trace'
        yield backend, backend, 'reject'
        for target in targets:
            yield backend, target, 'measure'


def compare(probe, system, output):
    probe = probe.resolve(strict=True)
    identity = digest(probe)
    output.mkdir(parents=True)
    results = []
    comparison = Comparison()
    for backend, target, mode in cases(system):
        directory = output / f'{backend}-{target}-{mode}'
        directory.mkdir()
        if digest(probe) != identity:
            raise ValueError('H2 executable changed before launch')
        print(directory.name, flush=True)
        with TemporaryDirectory(prefix='cgpui-h2-') as tmp:
            folder = Path(tmp)
            run(probe, backend, folder, directory, mode == 'measure', system,
                target=None if target == 'dual' else target, reject_target=mode == 'reject')
            package = package_evidence(folder, target)
        if digest(probe) != identity:
            raise ValueError('H2 executable changed during the comparison')
        results.append(comparison.record(directory, system, backend, target, mode, package))
    adapter, scale, framebuffer = comparison.device
    summary = dict(level='T2', physical='unverified', system=system, adapter=adapter, software=False,
                   scale=scale, framebuffer=framebuffer, probe_sha256=identity, cases=results)
    with (output / 'matrix.json').open('x', encoding='utf-8') as stream:
        json.dump(summary, stream, indent=2)
    print(f'H2 comparison: {len(results)} cases, physical=unverified', flush=True)


def main(argv=None):
    systems = {'win32': ('win32',), 'linux': ('x11', 'wayland'), 'darwin': ('cocoa',)}
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('probe', type=Path)
    parser.add_argument('--system', choices=systems.get(sys.platform, ()), required=True)
    parser.add_argument('--output', type=Path, required=True, help='new directory, never reused')
    args = parser.parse_args(argv)
    try:
        compare(args.probe, args.system, args.output)
        return 0
    except (ValueError, OSError, KeyError, RuntimeError, TypeError, subprocess.SubprocessError) as exc:
        print(f'H2 comparison failed: {exc}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
