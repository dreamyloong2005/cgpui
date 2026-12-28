"""Build the Studio app and its scenario driver in a newly staged mcpp workspace."""
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
from time import perf_counter_ns

from .build import parse_build
from .consumers import select_artifacts
from .studio_elf_source import check, write
from .studio_elf_profiles import CANDIDATES

TARGETS = {'lab_studio': 'example-studio', 'lab_studio_probe': 'tests-studio'}
MEMBERS = ('third_party/plutovg', 'examples/studio', 'tests/studio')
OVERRIDES = ('LD_PRELOAD', 'LD_AUDIT', 'GCC_EXEC_PREFIX', 'COMPILER_PATH', 'LIBRARY_PATH',
             'CPATH', 'C_INCLUDE_PATH', 'CPLUS_INCLUDE_PATH', 'BASH_ENV', 'MAKEFLAGS', 'GNUMAKEFLAGS')


def check_environment():
    if any(os.environ.get(key) for key in OVERRIDES):
        raise ValueError('Unset compiler, linker and shell overrides before the Studio trial')


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def compile_clean(folder, profile, jobs):
    if profile not in ('release', *CANDIDATES) or type(jobs) is not int or not 1 <= jobs <= 16:
        raise ValueError('Unrecognized profile or job count')
    check_environment()
    root, evidence = folder / 'source', folder / 'build'
    if any(root.rglob('target')) or os.path.lexists(root / '.mcpp'):
        raise ValueError('Refusing to reuse a configured workspace')
    identity = check(folder)
    evidence.mkdir()
    db = evidence / 'commands.json'
    flags = ['--release'] if profile == 'release' else ['--profile', profile]
    args = [arg for member in MEMBERS for arg in ('-p', member)]
    env = dict(os.environ, LC_ALL='C', MCPP_COMPILE_COMMANDS=str(db))
    with (evidence / 'mcpp.log').open('xb') as log:
        start = perf_counter_ns()
        proc = subprocess.run(['bash', 'scripts/dev/build.sh', *flags, '--cache', 'local', '-j', str(jobs),
                               *args, '--message-format', 'json'], cwd=root, stdout=subprocess.PIPE,
                              stderr=log, env=env, timeout=3600, check=True)
        elapsed = perf_counter_ns() - start
    # Raw mcpp events can include private launch settings.
    version, data = parse_build(proc.stdout)
    config = data['configuration']
    files = select_artifacts(data, root / 'target', TARGETS, profile=profile)
    directory = Path(config['outputDir']).resolve(strict=True)
    if (config['triple'] != 'x86_64-pc-linux-gnu' or directory.parent != root / 'target/x86_64-linux-gnu'
            or any(path != directory / 'bin' / TARGETS[name] / name for name, path in files.items())):
        raise ValueError('Unexpected Linux x86_64 mcpp outputs')
    if check(folder) != identity:
        raise ValueError('Inputs changed during build')
    receipt = dict(source_sha256=identity, mcpp=version, profile=profile, triple=config['triple'],
                   fingerprint=config['fingerprint'], directory=directory.name,
                   compilation_ns=elapsed, jobs=jobs, cache='local', commands=digest(db),
                   graph=digest(directory / 'build.ninja'), specs=digest(directory / 'mcpp-clean-link.specs'),
                   programs={key: digest(path) for key, path in files.items()},
                   gcc=subprocess.check_output(['/usr/bin/g++', '-dumpfullversion'], text=True).strip(),
                   linker=subprocess.check_output(['ld', '--version'], text=True).splitlines()[0])
    write(evidence / 'receipt.json', json.dumps(receipt, indent=2).encode())
    return receipt
