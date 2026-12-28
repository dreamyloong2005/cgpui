"""Build the baseline with the workspace wrapper, never by scanning old outputs."""
import json
import os
from pathlib import Path
import re
import subprocess

from .consumers import select_artifacts
from .lab_policy import ENTRIES, MEMBERS as PACKAGES, TRIPLE

ROOT = Path(__file__).resolve().parents[3]


def parse_build(stdout):
    # Do not publish the raw events: artifact launch settings include the host environment.
    builds = []
    for line in stdout.splitlines():
        if line.strip():
            event = json.loads(line)
            if event['kind'] == 'mcpp.build':
                builds.append(event)
    if len(builds) != 1:
        raise ValueError('Expected exactly one mcpp.build result')
    return builds[0]['mcpp']['version'], builds[0]['data']


def compiler_settings(database, source):
    matches = [entry['arguments'] for entry in database
               if (Path(entry['directory']) / entry['file']).resolve() == source]
    if len(matches) != 1:
        raise ValueError(f'Expected one compile command for {source}')
    compiler, *arguments = matches[0]
    flags = [arg for arg in arguments if arg.startswith(
        ('/std:', '/O', '/MT', '/MD', '/GL', '/Gy', '/Gw', '/arch:', '/DNDEBUG',
         '-std=', '-O', '-march=', '-flto', '-DNDEBUG', '-fdata-sections', '-ffunction-sections'))]
    return Path(compiler), flags


def build(directory):
    wrapper = (['pwsh', '-NoProfile', '-File', 'scripts/dev/build.ps1'] if os.name == 'nt'
               else ['bash', 'scripts/dev/build.sh'])
    targets = [arg for member in PACKAGES for arg in ('-p', member)]
    database = directory / 'commands.json'
    log = directory / 'build.log'
    with log.open('xb') as stream:
        result = subprocess.run(
            [*wrapper, *targets, '--release', '--message-format', 'json'],
            env=dict(os.environ, MCPP_COMPILE_COMMANDS=str(database)), cwd=ROOT,
            stdout=subprocess.PIPE, stderr=stream, timeout=1200, check=True)
    version, data = parse_build(result.stdout)
    files = select_artifacts(data, ROOT / 'target')
    commands = json.loads(database.read_bytes())
    compiler, flags = compiler_settings(commands, ROOT / 'examples/component_lab/main.cpp')
    resolved = re.search(r'Resolved\s+.*?(\d+\.\d+(?:\.\d+)+)', log.read_text(
        encoding='utf-8', errors='replace'))
    config = data['configuration']
    if config['triple'] == TRIPLE:
        for path in ENTRIES.values():
            source = ROOT / 'examples' / path
            entries = [e for e in commands if Path(e['file']).name == source.name]
            if compiler_settings(entries, source) != (compiler, flags):
                raise ValueError(f'Different MSVC settings for {path}')
    metadata = {key: config[key] for key in ('profile', 'triple', 'fingerprint')}
    metadata.update(mcpp=version, packages=list(PACKAGES), compiler=str(compiler),
                    compiler_version=resolved[1] if resolved else None, lab_main_flags=flags)
    return files, metadata


def revision():
    def git(*args):
        return subprocess.check_output(['git', *args], cwd=ROOT, timeout=30).strip()
    return dict(head=git('rev-parse', 'HEAD').decode('ascii'),
                dirty=bool(git('status', '--porcelain', '--untracked-files=normal')))
