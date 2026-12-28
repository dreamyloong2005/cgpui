"""Verify the ordinary Release and gc + line-tables profiles without replaying Ninja commands."""
from hashlib import sha256
import json
import os
from pathlib import Path
import re

from .studio_elf_compile import TARGETS, digest
from .studio_elf_objects import normalized, plugin_input
from .studio_elf_profiles import CANDIDATES
from .studio_elf_source import check
from .svg_elf_build import commands
from .svg_elf_graph import gcc_links

PROGRAM, DRIVER = TARGETS


def alignment(edges, flags):
    app, probe = edges[PROGRAM], edges[DRIVER]
    if (not app or not probe or normalized(app[0]) != 'obj/cgpui_example-studio/main.o'
            or normalized(probe[0]) != 'obj/cgpui_tests-studio/native.o'
            or app[1:] != probe[1:] or flags[PROGRAM] != flags[DRIVER]):
        raise ValueError('Studio and its native driver must differ only in their entry object')
    inputs = [normalized(item) for item in app]
    if len(set(inputs)) != len(inputs):
        raise ValueError('Ambiguous package instance in Studio link')
    return sha256('\n'.join(inputs).encode()).hexdigest()


def compilation(database, directory, edges, profile, source):
    result = commands(database, directory, edges, profile)
    if len(database) != sum(result['unique_inputs'].values()):
        raise ValueError('Unexpected translation units in the isolated Studio graph')
    optimization = CANDIDATES[profile].flags() if profile in CANDIDATES else ['-O2']
    common = []
    for entry in database:
        args = entry['arguments']
        # Only Studio and its transitive C/C++ dependencies are compiled here.
        name = Path(entry['file']).resolve(strict=True)
        output = Path(entry['output'])
        if (Path(entry['directory']) != directory or not name.is_relative_to(source)
                or name != Path(args[-3]).resolve(strict=True) or '-march=native' in args or '-UNDEBUG' in args
                or args[-4] != '-c' or args[-2:] != ['-o', str(output)] or not output.is_relative_to(directory)):
            raise ValueError('Unexpected Studio source or output')
        remap = [arg for arg in args if arg.startswith('-ffile-prefix-map=')]
        expected = [f'-ffile-prefix-map={source}=.'] if profile in CANDIDATES or name.suffix == '.cpp' else []
        if remap != expected:
            raise ValueError('Expected source path normalization')
        shared = [arg.replace(str(source), '$SOURCE') for arg in args[:-1]
                  if arg not in (*expected, *optimization, '-g1', '-gz=zlib')]
        common.append([*shared, normalized(output.relative_to(directory).as_posix())])
    result['common_sha256'] = sha256(json.dumps(sorted(common)).encode()).hexdigest()
    return result


def object_hash(directory, objects, lto=None):
    records = []
    for name in objects:
        obj = directory / name
        if not obj.is_file() or obj.resolve(strict=True) != obj:
            raise ValueError(f'Expected regular Studio input: {name}')
        data = obj.read_bytes()
        if lto is not None and plugin_input(data) != lto:
            raise ValueError(f'Unexpected LTO mode in {name}')
        records.append((normalized(name), sha256(data).hexdigest()))
    return sha256(json.dumps(records).encode()).hexdigest()


def verified(folder, profile):
    source, build = folder / 'source', folder / 'build'
    data = json.loads((build / 'receipt.json').read_bytes())
    if (data['source_sha256'] != check(folder) or data['profile'] != profile or data['cache'] != 'local'
            or data['triple'] != 'x86_64-pc-linux-gnu'
            or not re.fullmatch('[0-9a-f]{16}', data['directory'])):
        raise ValueError('Unexpected Studio receipt')
    directory = source / 'target/x86_64-linux-gnu' / data['directory']
    files = {name: directory / 'bin' / owner / name for name, owner in TARGETS.items()}
    required = dict(graph=directory / 'build.ninja', specs=directory / 'mcpp-clean-link.specs',
                    commands=build / 'commands.json')
    for key, path in (files | required).items():
        expected = data['programs'][key] if key in files else data[key]
        if path.resolve(strict=True) != path or digest(path) != expected:
            raise ValueError(f'Changed Studio build output: {key}')
    edges, flags, owners = gcc_links(required['graph'].read_text('utf8'), directory, os.getenv('VULKAN_SDK'),
                                     profile, TARGETS)
    data['objects'] = owners
    data['input_order_sha256'] = alignment(edges, flags)
    data['compilation'] = compilation(json.loads(required['commands'].read_bytes()), directory, edges, profile, source)
    shared = [arg.replace(str(directory), '$BUILD') for arg in flags[PROGRAM]
              if arg not in ('-Wl,--gc-sections', '-gz=zlib', '-flto')]
    data['link_flags_sha256'] = sha256(json.dumps(shared).encode()).hexdigest()
    lto = profile in CANDIDATES and CANDIDATES[profile].lto
    data['app_objects_sha256'] = object_hash(directory, edges[PROGRAM], lto)
    object_hash(directory, edges[DRIVER][:1], lto)
    data['lto_objects'] = len(edges[PROGRAM]) + 1 if lto else 0
    return data, files, directory, edges[PROGRAM], flags[PROGRAM]
