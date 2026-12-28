"""Measure mcpp range test executables without launching them or resolving transitive loads."""
import hashlib
from pathlib import Path

from . import elf_dynamic, macos_imports, windows
from .media_http_policy import check_transport
from .svg_elf_symbols import tool


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def pe_imports(binary, command):
    args = command.get('arguments')
    if not isinstance(args, list) or not args or not isinstance(args[0], str):
        raise ValueError('Missing MSVC compiler')
    compiler = Path(args[0])
    if (compiler.name.lower() != 'cl.exe' or not compiler.is_absolute() or
            compiler.resolve() != compiler or not compiler.is_file() or not compiler.with_name('dumpbin.exe').is_file()):
        raise ValueError('Expected absolute MSVC toolchain paths')
    return windows.inspect(binary, compiler)['direct_imports']


def inspect(binary, command, platform, http):
    before = digest(binary)
    symbols = None
    if platform == 'win32':
        libraries = pe_imports(binary, command)
    elif platform == 'linux':
        tags = elf_dynamic.tags(tool('readelf', '-Wd', binary).decode('utf8'))
        libraries = elf_dynamic.needed(tags)
    elif platform == 'darwin':
        libraries, symbols = macos_imports.dependencies(binary, binary.read_bytes())
    else:
        raise ValueError(f'Unsupported media platform: {platform}')
    if not libraries or len(libraries) != len(set(libraries)):
        raise ValueError(f'{binary.name}: missing or duplicate direct dependencies')
    check_transport(binary.name, libraries, target=platform if http else None, symbols=symbols)
    if before != digest(binary):
        raise ValueError(f'{binary.name}: changed during inspection')
    return dict(bytes=binary.stat().st_size, sha256=before, direct_imports=sorted(libraries))


def report(programs, platform, profile, names, *, mjpeg=False):
    """Only publish a complete set of distinct, unchanged images from one build directory."""
    seen, inventory, directories = set(), {}, set()
    for binary, evidence in programs.items():
        stat = binary.stat()
        key = stat.st_dev, stat.st_ino
        directories.add(binary.parents[2])
        if (key in seen or binary.name in inventory or binary.resolve() != binary or
                evidence['bytes'] != stat.st_size or evidence['sha256'] != digest(binary)):
            raise ValueError(f'{binary.name}: substituted or reused program')
        seen.add(key)
        inventory[binary.name] = evidence
    expected = {name + ('.exe' if platform == 'win32' else '') for name in names}
    count = 12 if mjpeg else 9
    if len(seen) != count or inventory.keys() != expected or len(directories) != 1:
        raise ValueError(f'Expected {count} programs from one mcpp configuration')
    return dict(platform=platform, profile=profile, evidence='direct-imports-only', programs=inventory)
