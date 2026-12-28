"""Verify an actual self-launched Studio paint stack against its isolated debug archive."""
from hashlib import sha256
import re
import subprocess
import tomllib

from .studio_archive import unpack
from .studio_elf_inputs import PROGRAM
from .svg_elf_symbols import verify_pair


def debugger_version():
    return subprocess.check_output(['/usr/bin/gdb', '-nx', '-nh', '--version'], text=True).splitlines()[0]


def aliases(source):
    result = {}
    for name in ('studio', 'dock'):
        folder = source / 'examples' / name
        package = tomllib.loads((folder / 'mcpp.toml').read_text('utf8'))['package']
        if package['name'] != f'example-{name}' or not re.fullmatch(r'\d+\.\d+\.\d+', package['version']):
            raise ValueError('Unexpected mcpp example identity')
        result[f"example-{name}@{package['version']}"] = f'examples/{name}'
    return result


def frames(output, source):
    """Look for paint -> dock -> application main in one successful run, in that order."""
    if (not output.rstrip().endswith('exited normally]') or 'received signal' in output
            or output.count('Temporary breakpoint 1,') != 1):
        raise ValueError('Studio did not stop once and exit normally')
    wanted = [('lab::studio::Panels::paint', 'examples/studio/paint.cpp'),
              ('lab::dock::Scene::paint', 'examples/dock/scene.cpp'),
              ('main', 'examples/studio/main.cpp')]
    names, found = aliases(source), []
    for line in output.split('Temporary breakpoint 1,')[1].splitlines():
        match = re.fullmatch(r'#(\d+)\s+(?:0x[a-f0-9]+ in )?(.+?) at (.+):([1-9]\d*)', line)
        if not match or len(found) == len(wanted):
            continue
        func, file = wanted[len(found)]
        prefix, _, tail = match[3].partition('/')
        if (not re.match(re.escape(func) + r'\s*\(', match[2])
                or f'{names.get(prefix)}/{tail}' != file):
            continue
        if (not found and match[1] != '0') or (found and int(match[1]) <= found[-1]['frame']):
            raise ValueError('Unexpected Studio stack order')
        number = int(match[4])
        lines = (source / file).read_text('utf8').splitlines()
        if number > len(lines) or not lines[number - 1].strip():
            raise ValueError('Invalid Studio source line')
        found.append(dict(frame=int(match[1]), function=func, source=file, line=number))
    if len(found) != len(wanted):
        raise ValueError('Incomplete Studio paint stack')
    return found


def unwind(exe, root, bundle, env, source):
    """Only launch the unpacked, verified test workspace app. Never connect to an existing process."""
    identity = bundle['build_id']
    if (not re.fullmatch(r'[0-9a-f]{40}', identity) or exe != root / 'unpacked' / PROGRAM
            or exe.resolve(strict=True) != exe or list(exe.parent.iterdir()) != [exe]
            or sha256(exe.read_bytes()).hexdigest() != bundle['runtime']['sha256']):
        raise ValueError('Expected a Studio program with GNU build ID')
    debug = root / 'debug-root'
    file = debug / '.build-id' / identity[:2] / (identity[2:] + '.debug')
    debug.mkdir()
    file.parent.mkdir(parents=True)
    data = unpack(root / 'symbols.zip', bundle['symbols'], file)
    pair = verify_pair(exe.read_bytes(), data, PROGRAM + '.debug')
    if pair != (identity, bundle['debuglink_crc32']):
        raise ValueError('Wrong debug archive for staged app')
    paths = [arg for key, path in aliases(source).items()
             for arg in ('-ex', f'set substitute-path {key} {source / path}')]
    args = ['/usr/bin/gdb', '-q', '-nx', '-nh', '-batch', '-iex', 'set auto-load off',
            '-iex', 'set debuginfod enabled off', '-iex', f'set debug-file-directory {debug}',
            *paths, '-ex', f'directory {source}',
            '-ex', 'set startup-with-shell off', '-ex', 'set disable-randomization off',
            '-ex', 'set print thread-events off', '-ex', 'set width 0', '-ex', 'set print frame-arguments none',
            '-ex', 'tbreak lab::studio::Panels::paint', '-ex', 'run', '-ex', 'bt', '-ex', 'continue',
            '--args', './' + PROGRAM]
    log = root / 'unwind.log'
    with log.open('xb') as stream:
        result = subprocess.run(args, cwd=exe.parent, env=env, timeout=90, stdout=stream, stderr=subprocess.STDOUT)
    if result.returncode:
        raise ValueError(f'Failed to run Studio under GDB: {log}')
    return frames(log.read_text('utf8'), source)
