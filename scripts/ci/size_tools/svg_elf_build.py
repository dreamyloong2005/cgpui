"""Bind the Linux trial to one wrapper invocation and its complete set of C/C++ inputs."""
from collections import Counter
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from .build import ROOT, parse_build
from .consumers import select_artifacts
from .studio_elf_profiles import CANDIDATES
from .svg_elf_graph import parse
from .svg_targets import targets


def commands(database, directory, edges, profile):
    wanted = set().union(*edges.values())
    rows = set()
    compilers = Counter()
    profile_flags = CANDIDATES[profile].flags() if profile in CANDIDATES else ['-O2']
    flags = [*profile_flags, '-ffunction-sections', '-fdata-sections', '-fPIC']
    if profile == 'dev-lines' or profile in CANDIDATES:
        flags.extend(['-g1', '-gz=zlib'])
    if profile == 'release' or profile in CANDIDATES:
        flags.append('-DNDEBUG')
    for entry in database:
        compiler, *args = entry['arguments']
        if '-o' not in args:
            continue
        output = Path(entry['directory']) / args[args.index('-o') + 1]
        if not output.is_relative_to(directory):
            continue
        obj = output.relative_to(directory).as_posix()
        if obj not in wanted:
            continue
        cc = obj.startswith('obj/vendor_plutovg/')
        expected = '/usr/bin/gcc' if cc else '/usr/bin/g++'
        options = [arg for arg in args if arg.startswith(('-std=', '-O', '-g', '-fdata-', '-ffunction-',
                                                         '-fno-', '-flto', '-fPIC', '-DNDEBUG'))]
        standard = '-std=c11' if cc else '-std=c++23'
        if compiler != expected or obj in rows or sorted(options) != sorted([standard, *flags]):
            raise ValueError(f'Unexpected compile command: {obj}')
        rows.add(obj)
        compilers[compiler] += 1
    if rows != wanted:
        raise ValueError('Missing compile commands for ELF link inputs')
    return dict(unique_inputs=dict(compilers), flags=flags)


def build(profile, studio):
    if profile not in ('release', 'dev-lines'):
        raise ValueError('Expected release or dev-lines')
    mode = ['--release'] if profile == 'release' else ['--profile', profile]
    members, outputs = targets(studio, media=False)
    args = [arg for member in members for arg in ('-p', member)]
    with TemporaryDirectory() as temp:
        database = Path(temp) / 'commands.json'
        run = subprocess.run(['bash', 'scripts/dev/build.sh', *mode, '-j', '2', *args,
                              '--message-format', 'json'], cwd=ROOT, check=True, timeout=3600,
                             env=dict(os.environ, MCPP_COMPILE_COMMANDS=str(database)), stdout=subprocess.PIPE)
        # The launch environment in mcpp events isn't public evidence.
        version, data = parse_build(run.stdout)
        config = data['configuration']
        files = select_artifacts(data, ROOT / 'target', outputs, profile=profile)
        directory = Path(config['outputDir']).resolve(strict=True)
        if (config['triple'] != 'x86_64-pc-linux-gnu' or directory.parent != ROOT / 'target/x86_64-linux-gnu'
                or any(path != directory / 'bin' / outputs[name] / name for name, path in files.items())):
            raise ValueError('Expected native x86_64 Linux probe outputs')
        graph = (directory / 'build.ninja').read_bytes()
        edges, flags, group, counts = parse(graph.decode('utf8'), directory, os.getenv('VULKAN_SDK'), profile, studio)
        compiled = commands(json.loads(database.read_bytes()), directory, edges, profile)
    inputs = set().union(*edges.values())
    specs = directory / 'mcpp-clean-link.specs'
    if any(not p.is_file() or p.resolve(strict=True) != p for p in [specs, *(directory / o for o in inputs)]):
        raise ValueError('Expected regular workspace inputs')
    metadata = dict(mcpp=version, triple=config['triple'], profile=profile, fingerprint=config['fingerprint'],
                    graph_sha256=sha256(graph).hexdigest(), specs_sha256=sha256(specs.read_bytes()).hexdigest(),
                    members=members, compilation=compiled, objects_per_link=counts, archive_members=group,
                    gcc=subprocess.check_output(['/usr/bin/g++', '-dumpfullversion'], text=True).strip(),
                    linker=subprocess.check_output(['ld', '--version'], text=True).splitlines()[0])
    return directory, files, edges, flags, metadata
