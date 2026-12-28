"""Package a trusted pair of Slang mesh functions for the experimental S3 pipeline."""
import argparse
from pathlib import Path

from effect_sources import snapshot
import mesh_metal
import shader_package as package
import shader_capabilities as capabilities

WRAPPER = Path(__file__).with_name('effects') / 'mesh.slang'
BACKENDS = {'dx12': ('dxil', 1), 'vulkan': ('spirv', 2), 'metal': ('metal', 3)}


def float_vector(data, width):
    return (data['kind'] == 'vector' and data['elementCount'] == width
            and data['elementType']['scalarType'] == 'float32')


def check_io(field, semantic, width, binding, label='S3'):
    if (field['semanticName'] != semantic or field.get('semanticIndex', 0) != 0
            or not float_vector(field['type'], width) or field.get('binding') != binding):
        raise ValueError(f'Unexpected {label} {semantic} layout')


def validate_reflection(info, target, stage, *, label='S3'):
    fields = package.push_fields(info, target, stage, label)
    if (len(fields) != 1 or fields[0]['name'] != 'v'
            or fields[0]['binding'] != dict(kind='uniform', offset=0, size=64, elementStride=16)
            or fields[0]['type']['kind'] != 'array' or fields[0]['type']['elementCount'] != 4
            or not float_vector(fields[0]['type']['elementType'], 4)):
        raise ValueError(f'Expected {label} float4[4] push constants')
    entry = info['entryPoints'][0]
    if len(entry['parameters']) != 1:
        raise ValueError(f'Expected one {label} input struct')
    inputs = entry['parameters'][0]['type']['fields']
    result = entry['result']
    if stage == 'vertex':
        if len(inputs) != 2:
            raise ValueError(f'Expected {label} position and color')
        check_io(inputs[0], 'POSITION', 3, dict(kind='varyingInput', index=0), label)
        check_io(inputs[1], 'COLOR', 4, dict(kind='varyingInput', index=1), label)
        varyings, kind = result['type']['fields'], 'varyingOutput'
    else:
        check_io(result, 'SV_TARGET', 4, dict(kind='varyingOutput', index=0), label)
        varyings, kind = inputs, 'varyingInput'
    if len(varyings) != 2:
        raise ValueError(f'Expected {label} clip position and color')
    check_io(varyings[0], 'SV_POSITION', 4, None, label)
    check_io(varyings[1], 'COLOR', 4, dict(kind=kind, index=0), label)


def check_spirv(stage, words):
    capabilities.check_spirv('S3', stage, words)


def check_dxil(stage, data):
    capabilities.check_dxil('S3', stage, data)


def compile_stage(folder, compiler, target, stage):
    if target == 'metal':
        return mesh_metal.compile_stage(folder, compiler, stage)
    data = package.compile_stage(folder, compiler, target, stage, WRAPPER, validate_reflection,
                                 check_spirv=check_spirv)
    if target == 'dxil':
        check_dxil(stage, data)
    return data


def build(source, destination, *, target=None):
    if source.suffix != '.slang' or destination.suffix != '.cgmesh':
        raise ValueError('Expected a .slang input and a separate .cgmesh output')
    files = snapshot(source)
    wrapper, targets, ident = WRAPPER, package.TARGETS, None
    if target is not None:
        if target not in BACKENDS:
            raise ValueError('Expected dx12, vulkan or metal')
        key, ident = BACKENDS[target]
        if key == 'metal':
            mesh_metal.check_sources(files)
            wrapper, targets = mesh_metal.WRAPPER, {key: mesh_metal.FLAGS}
        else:
            targets = {key: package.TARGETS[key]}
    package.build_snapshot(source.name, files, destination, wrapper=wrapper,
                           include='user_mesh.slang', magic=b'CGMP', parameter_bytes=64,
                           compile_stage=compile_stage, targets=targets, single_target=ident)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('source', type=Path)
    parser.add_argument('-o', '--output', type=Path, required=True)
    parser.add_argument('--target', choices=BACKENDS, help='Single-backend v2 package; default: dual v1')
    args = parser.parse_args(argv)
    try:
        build(args.source.resolve(), args.output.resolve(), target=args.target)
    except (OSError, ValueError, KeyError) as exc:
        parser.error(str(exc))
    print(args.output)


if __name__ == '__main__':
    main()
