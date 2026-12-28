"""Produce local diagnostic MSVC maps without changing the Release build or its flags."""
from hashlib import sha256
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory

from .studio_links import checked_edges, package
from .studio_pe import verify_relink
from .studio_symbols import summarize


def preflight(destination):
    if os.path.lexists(destination):
        raise FileExistsError(f'Map directory already exists: {destination}')
    if not destination.parent.is_dir():
        raise ValueError('Parent directory for maps must already exist')
    tool = shutil.which('dumpbin.exe')
    linker = Path(tool).resolve().with_name('link.exe') if tool else None
    if not linker or not linker.is_file() or not os.environ.get('LIB'):
        raise ValueError('Maps require a Visual Studio x64 developer shell with link.exe and LIB')
    return linker


def relink(linker, directory, scratch, name, objects, libraries):
    # Only allowlisted relative object paths and library names, never a Ninja command.
    # Each .rsp contains the original object order. No diagnostic EXE is launched.
    response = scratch / (name + '.rsp')
    response.write_text('\n'.join(objects) + '\n', encoding='utf-8-sig')
    exe = scratch / (name + '.exe')
    result = subprocess.run([linker, '/nologo', f'/OUT:{exe}', '/MAP', f'@{response}', *libraries],
                            cwd=directory, stdout=subprocess.PIPE, timeout=180)
    if result.returncode:
        detail = result.stdout.decode(errors='replace').strip()
        raise ValueError(f'Map relink failed for {name} ({result.returncode}): {detail}')
    return exe


def verified_edges(root, inventory):
    graph = (root.parent / 'build.ninja').read_bytes()
    if sha256(graph).hexdigest() != inventory['build']['graph_sha256']:
        raise ValueError('mcpp graph changed before map relink')
    return checked_edges(graph.decode('utf-8'))


def check_default_symbol(consumer):
    # A link input is not evidence of retained code. Check Lib:Object as well
    # as direct objects, including data rows. Studio plays media but has no SRT loader.
    def check(symbol, owner):
        leaf = owner.replace(b'\\', b'/').rsplit(b'/', 1)[-1].rsplit(b':', 1)[-1]
        if (leaf == b'compact_upload.obj' or b'?set_compact_uploads@Chart@charts@cgpui@@' in symbol or
                (b'StripAtlas@' in symbol and b'@charts@cgpui@@' in symbol)):
            raise ValueError('retained optional chart packer')
        if consumer != 'lab_media' and (
                leaf == b'subtitles_srt.obj' or b'?parse_srt@Subtitles@media@cgpui@@' in symbol):
            raise ValueError('retained optional SRT parser')
        # Generic filenames like devices.obj can belong to other packages.
        if consumer != 'lab_media' and (
                b'?xaudio_devices@media@cgpui@@' in symbol or b'?open_xaudio_device@media@cgpui@@' in symbol or
                b'?watch_xaudio_devices@media@cgpui@@' in symbol or
                b'OutputPicker@media@lab@@' in symbol or b'OutputMonitor@media@lab@@' in symbol or
                leaf in (b'output_picker.obj', b'output_monitor.obj')):
            raise ValueError('retained optional output selection')
    return check


def collect(root, inventory, destination, linker):
    edges = verified_edges(root, inventory)
    return collect_edges(root, inventory, destination, linker, edges, package)


def collect_edges(root, inventory, destination, linker, edges, package_for):
    """Replay only edges already validated by the corresponding consumer policy."""
    if os.path.lexists(destination):
        raise FileExistsError(f'Map directory already exists: {destination}')
    results = {}
    with TemporaryDirectory(dir=destination.parent.resolve()) as folder:
        scratch = Path(folder)
        maps = scratch / 'maps'
        maps.mkdir()
        for name, edge in edges.items():
            original = (root / package_for(name) / (name + '.exe')).read_bytes()
            if sha256(original).hexdigest() != inventory['consumers'][name]['exe_sha256']:
                raise ValueError(f'Release artifact changed before map relink: {name}')
            exe = relink(linker, root.parent, scratch, name, edge.objects, edge.libraries)
            try:
                digest = verify_relink(original, exe.read_bytes())
                path = exe.with_suffix('.map')
                data = path.read_bytes()
                symbols = summarize(data, edge.objects, check_symbol=check_default_symbol(name))
            except ValueError as error:
                raise ValueError(f'{name}: {error}') from error
            results[name] = dict(filename=path.name, map_sha256=sha256(data).hexdigest(),
                                 normalized_pe_sha256=digest, symbols=symbols)
            path.rename(maps / path.name)
        if sha256((root.parent / 'build.ninja').read_bytes()).hexdigest() != inventory['build']['graph_sha256']:
            raise ValueError('mcpp graph changed during map relink')
        # Windows rename never replaces an existing directory. Publish only maps, as a group.
        maps.rename(destination)
    return results
