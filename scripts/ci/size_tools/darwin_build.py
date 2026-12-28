"""One arm64 mcpp invocation; do not replay Ninja or publish raw launch settings."""
import os
from pathlib import Path
import platform
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

from .build import ROOT, parse_build
from .consumers import select_artifacts
from .darwin_inputs import collect


def inspect(version, data, database, target, *, entries, inventory, ownership, field, evidence):
    config = data['configuration']
    if not re.fullmatch(r'(arm64|aarch64)-apple-(darwin|macosx?)(\d+(\.\d+)*)?', config['triple']):
        raise ValueError('Expected a Darwin arm64 build')
    root = Path(config['outputDir']).resolve(strict=True)
    names = [Path(key).name for key in entries]
    selected = select_artifacts(data, target, names)
    if any(selected[Path(key).name] != root / 'bin' / key for key in entries):
        raise ValueError('Unexpected mcpp consumer output layout')
    before = inventory(root / 'bin')
    if before.keys() != entries.keys():
        raise ValueError('Consumer lists disagree')
    links = collect(ROOT, root, database, {'bin/' + name for name in entries})
    programs = {}
    for name, row in before.items():
        inputs = links['edges']['bin/' + name]
        counts = ownership(ROOT, name, inputs, links['objects'])
        programs[name] = {**row, field: counts, 'link_inputs': len(inputs)}
    if before != inventory(root / 'bin'):
        raise ValueError('Consumer binaries changed during inventory')
    return dict(evidence=evidence, mcpp=version, profile=config['profile'], triple=config['triple'],
                fingerprint=config['fingerprint'], programs=programs, links=links)


def release(entries, jobs, inspect_build):
    if sys.platform != 'darwin' or platform.machine() != 'arm64' or os.environ.get('MACOSX_DEPLOYMENT_TARGET') != '26.0':
        raise ValueError('Requires native arm64 macOS and MACOSX_DEPLOYMENT_TARGET=26.0')
    command = ['bash', 'scripts/dev/build.sh', '--release', '-j', str(jobs), '--message-format', 'json']
    for source in entries.values():
        command.extend(['-p', Path(source).parent.as_posix()])
    with TemporaryDirectory(prefix='cgpui-darwin-release-') as folder:
        database = Path(folder).resolve() / 'commands.json'
        result = subprocess.run(command, cwd=ROOT, check=True, timeout=3600, stdout=subprocess.PIPE,
                                env=dict(os.environ, MCPP_COMPILE_COMMANDS=str(database)))
        version, data = parse_build(result.stdout)
        return inspect_build(version, data, database.read_bytes(), ROOT / 'target')
