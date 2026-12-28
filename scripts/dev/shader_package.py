"""Shared offline compiler, staged envelope and build receipt for trusted Slang."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from struct import pack
from tempfile import TemporaryDirectory

import compile_shaders as shared
from compile_dx12_shaders import FLAGS as DXIL_FLAGS
from shader_publication import publish

TARGETS = {'dxil': DXIL_FLAGS, 'spirv': [*shared.VULKAN_FLAGS, '-DCGPUI_CLIP_Y_UP=0']}
STAGES = ('vertex', 'fragment')
MAX_STAGE = 1024 * 1024


def checksum(data):
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return value


def push_fields(info, target, stage, label):
    entries = info['entryPoints']
    if (target not in TARGETS or stage not in STAGES
            or [(e['name'], e['stage']) for e in entries] != [(stage + '_main', stage)]):
        raise ValueError(f'Unexpected {label} entry point')
    params = info['parameters']
    kind = 'pushConstantBuffer' if target == 'spirv' else 'constantBuffer'
    if (len(params) != 1 or params[0]['name'] != 'push_constants'
            or params[0]['binding'] != {'kind': kind, 'index': 0}):
        raise ValueError(f'{label} does not allow additional resource bindings')
    return params[0]['type']['elementType']['fields']


def compile_stage(folder, compiler, target, stage, wrapper, validate_reflection,
                  *, check_spirv=shared.check_device_features, targets=TARGETS):
    output = folder / f'{stage}.{target}'
    reflection = folder / f'{stage}.{target}.json'
    shared.compile_one(compiler, str(folder / wrapper.name), stage + '_main', stage,
                       [*targets[target], '-reflection-json', str(reflection)], output)
    validate_reflection(json.loads(reflection.read_bytes()), target, stage)
    size = output.stat().st_size
    if not 32 <= size <= MAX_STAGE or size % 4:
        raise ValueError('Invalid stage size')
    data = output.read_bytes()
    if target == 'spirv':
        shared.run([shared.tool('SPIRV_VAL', 'spirv-val'), '--target-env', 'vulkan1.1', str(output)])
        if data[:8] != pack('<II', 0x07230203, 0x00010300):
            raise ValueError('Expected SPIR-V 1.3')
        check_spirv(stage, [int.from_bytes(data[i:i+4], 'little') for i in range(0, size, 4)])
    else:
        shared.run([shared.tool('DXC', 'dxc'), '-dumpbin', str(output)])
        if data[:4] != b'DXBC' or data[24:28] != pack('<I', size):
            raise ValueError('Invalid DXIL container')
    return data


def build_snapshot(name, files, destination, *, wrapper, include, magic, parameter_bytes, compile_stage,
                   stages=STAGES, targets=TARGETS, group_size=None, single_target=None, entry_names=None):
    version = 1
    first_tag = 1
    if single_target is not None:
        ids = {'dxil': 1, 'spirv': 2, 'metal': 3}
        if magic == b'CGCP':
            if (type(group_size) is not int or group_size not in (32, 64, 128)
                    or stages != ('compute', *STAGES)):
                raise ValueError('Expected S4 group size and compute, vertex, fragment stages')
        elif (magic != b'CGEF' and magic not in (b'CGMP', b'CGGM')) or group_size is not None or stages != STAGES:
            raise ValueError('Expected one S1, S3, S4 or S5 target')
        if (len(targets) != 1 or type(single_target) is not int
                or ids.get(next(iter(targets))) != single_target):
            raise ValueError('Expected one matching shader target')
        version = 2
        first_tag += (single_target - 1) * len(stages)
    user = files[Path(name)]
    wrapper_bytes = wrapper.read_bytes()
    compiler = shared.tool('SLANGC', 'slangc')
    manifest = dict(abi=version, parameter_bytes=parameter_bytes, compiler=shared.slangc_version(compiler),
                    source=name, source_sha256=sha256(user).hexdigest(),
                    dependencies={k.as_posix(): sha256(v).hexdigest() for k, v in files.items()},
                    wrapper_sha256=sha256(wrapper_bytes).hexdigest(), flags=targets, stages=[])
    destination.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=destination.parent) as tmp:
        folder = Path(tmp).resolve()
        (folder / wrapper.name).write_bytes(wrapper_bytes)
        if any(ch in name for ch in ('"', '\r', '\n', '\\')):
            raise ValueError('Invalid Slang file name')
        (folder / include).write_bytes(b'#include "app/' + name.encode('utf-8') + b'"\n')
        for relative, data in files.items():
            path = folder / 'app' / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        blob = bytearray(magic + pack('<I', version))
        if group_size is not None:
            blob += pack('<I', group_size)
            manifest['group_size'] = group_size
        if single_target is not None:
            blob += pack('<I', single_target)
            manifest['target_id'] = single_target
        for target in targets:
            for stage in stages:
                data = compile_stage(folder, compiler, target, stage)
                tag = len(manifest['stages']) + first_tag
                blob += pack('<III', tag, len(data), checksum(data)) + data
                entry = (entry_names or {}).get(stage, stage + '_main')
                manifest['stages'].append(dict(tag=tag, target=target, entry=entry,
                                               size=len(data), sha256=sha256(data).hexdigest()))
        manifest['package_sha256'] = sha256(blob).hexdigest()
        output = folder / 'package.bin'
        output.write_bytes(blob)
        meta = folder / 'manifest.json'
        meta.write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
        publish(output, meta, destination)


def main(build, description):
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument('source', type=Path)
    parser.add_argument('-o', '--output', type=Path, required=True)
    args = parser.parse_args()
    try:
        build(args.source.resolve(), args.output.resolve())
    except (OSError, ValueError, KeyError) as exc:
        parser.error(str(exc))
    print(args.output)
