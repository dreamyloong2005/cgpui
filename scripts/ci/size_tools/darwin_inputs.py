"""Bind explicit Darwin link inputs to their compile rows, object files and Ninja history."""
from hashlib import sha256
import json
from pathlib import Path

from metal_shader_payloads import require_macos_object
from .darwin_edges import link_edges


def digest(data):
    return sha256(data).hexdigest()


def history(data):
    lines = data.decode('utf-8').splitlines()
    if not lines or not lines[0].startswith('# ninja log v'):
        raise ValueError('Expected a Ninja build history')
    outputs = set()
    for line in lines[1:]:
        fields = line.split('\t')
        if len(fields) < 5 or not fields[3] or not fields[4]:
            raise ValueError('Incomplete Ninja history entry')
        outputs.add(fields[3])
    return outputs


def sources(database, root, directory, requested):
    # A database may include other mcpp targets. Only linked outputs count.
    result = {}
    for row in json.loads(database):
        cwd = Path(row['directory'])
        if cwd != directory:
            continue
        obj = (cwd / row['output']).relative_to(directory).as_posix()
        if obj not in requested:
            continue
        args = row['arguments']
        if (obj in result or not isinstance(args, list) or len(args) < 5
                or args[-4:] != ['-c', row['file'], '-o', row['output']]):
            raise ValueError(f'Conflicting or inconsistent compile command: {obj}')
        source = (cwd / row['file']).resolve(strict=True)
        if not source.is_file() or not source.is_relative_to(root):
            raise ValueError(f'Expected a workspace source: {obj}')
        result[obj] = source.relative_to(root).as_posix()
    # The mcpp C++ runtime shim need not have a project compile command.
    shim = 'obj/mcpp_ios_init.o'
    if shim in requested:
        if shim in result:
            raise ValueError('Unexpected project compile command for the mcpp runtime shim')
        result[shim] = None
    if missing := requested - result.keys():
        raise ValueError(f'Link inputs missing from compile database: {sorted(missing)[:3]}')
    return result


def collect(root, directory, database, targets):
    graph = (directory / 'build.ninja').read_bytes()
    log = (directory / '.ninja_log').read_bytes()
    edges = link_edges(graph.decode('utf-8'), targets)
    objects = {obj for inputs in edges.values() for obj in inputs}
    if missing := (objects | targets) - history(log):
        raise ValueError(f'Outputs missing from Ninja history: {sorted(missing)[:3]}')
    files = sources(database, root, directory, objects)
    entries = {}
    for obj in sorted(objects):
        path = directory / obj
        if not path.is_file() or path.resolve() != path or path.stat().st_size > 512 * 1024**2:
            raise ValueError(f'Expected a local object: {obj}')
        data = path.read_bytes()
        require_macos_object(obj, data)
        entries[obj] = dict(source=files[obj], bytes=len(data), sha256=digest(data))
    if graph != (directory / 'build.ninja').read_bytes() or log != (directory / '.ninja_log').read_bytes():
        raise ValueError('Build graph or Ninja log changed during inventory')
    return dict(build_sha256=digest(graph), history_sha256=digest(log), database_sha256=digest(database),
                edges=edges, objects=entries)
