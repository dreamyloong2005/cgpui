"""Run the repository wrapper once per profile, preserving only local build evidence."""
import json
import os
from pathlib import Path
import re
import subprocess
from time import perf_counter_ns

from .build import parse_build
from .consumers import select_artifacts
from .studio_msvc_files import digest, read, save
from .studio_msvc_source import BUILD_PROFILES, MEMBERS, check
from .svg_targets import targets


def build(folder, identity, profile, *, configure=False):
    if profile not in BUILD_PROFILES or any(os.getenv(k) for k in ('CL', '_CL_', 'LINK', '_LINK_')):
        raise ValueError('Unknown profile or MSVC overrides')
    check(folder, identity)
    source = folder / 'source'
    evidence = folder / profile
    evidence.mkdir()
    db = evidence / 'commands.json'
    args = ['pwsh', '-NoProfile', '-File', 'scripts/dev/build.ps1',
            '--profile', profile, '--cache', 'local', '-j', '1']
    if configure:
        args.append('--configure-only')
    else:
        args.extend(['--message-format', 'json'])
    args.extend(value for member in MEMBERS for value in ('-p', member))
    env = dict(os.environ, MCPP_JOBS='1', MCPP_COMPILE_COMMANDS=str(db))
    with (evidence / 'build.log').open('xb') as log:
        start = perf_counter_ns()
        proc = subprocess.run(args, cwd=source, stdout=log if configure else subprocess.PIPE, stderr=log,
                              check=True, env=env, timeout=10800)
        elapsed = perf_counter_ns() - start
    database = json.loads(read(db))
    if not database:
        raise ValueError('Missing compilation database')
    directory = Path(database[0]['directory'])
    if (not re.fullmatch('[0-9a-f]{16}', directory.name) or directory.resolve(strict=True) != directory
            or directory.parent != source / 'target/x86_64-windows-msvc'):
        raise ValueError('Unexpected Windows build directory')
    graph = directory / 'build.ninja'
    receipt = dict(profile=profile, configure_only=configure, source_sha256=identity,
                   directory=directory.name, jobs=1, cache='local', wall_ns=elapsed,
                   commands_sha256=digest(db), graph_sha256=digest(graph))
    if not configure:
        # Never persist raw mcpp events: they include local launch settings.
        version, data = parse_build(proc.stdout)
        config = data['configuration']
        outputs = targets(True)[1]
        selected = select_artifacts(data, source / 'target', outputs, profile=profile)
        if (config['triple'] != 'x86_64-pc-windows-msvc' or Path(config['outputDir']) != directory
                or any(p != directory / 'bin' / outputs[n] / (n + '.exe') for n, p in selected.items())):
            raise ValueError('Unexpected Windows build artifacts')
        receipt.update(mcpp=version, fingerprint=config['fingerprint'], triple=config['triple'],
                       ninja_log_sha256=digest(directory / '.ninja_log'),
                       programs={name: digest(path) for name, path in selected.items()})
    check(folder, identity)
    save(evidence / 'receipt.json', receipt)
    return receipt
