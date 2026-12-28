"""Package trusted S5 mesh functions with a single fragment-only graph input."""
import argparse
from pathlib import Path
import re
from struct import unpack_from

from effect_sources import snapshot
import graph_mesh_metal
import pack_mesh as mesh
import shader_capabilities as capabilities
import shader_package as package

WRAPPER = Path(__file__).with_name('effects') / 'graph_mesh.slang'


def validate_reflection(info, target, stage):
    params = info['parameters']
    if [p['name'] for p in params] != ['push_constants', 'graph_source']:
        raise ValueError('Unexpected S5 resource bindings')
    # The vertex stream, varyings, fragment result and constant layout are S3's.
    mesh.validate_reflection(dict(info, parameters=params[:1]), target, stage, label='S5')
    binding = dict(kind='descriptorTableSlot' if target == 'spirv' else 'shaderResource', index=0)
    texel = dict(kind='vector', elementCount=4, elementType=dict(kind='scalar', scalarType='float32'))
    shape = dict(kind='resource', baseShape='texture2D', resultType=texel)
    if params[1]['binding'] != binding or params[1]['type'] != shape:
        raise ValueError(f'{stage}: expected one S5 read-only Texture2D<float4> at slot 0')
    bindings = info['entryPoints'][0]['bindings']
    usage = [b['binding'] for b in bindings if b['name'] == 'graph_source']
    if usage != [dict(binding, used=int(stage == 'fragment'))]:
        raise ValueError(f'{stage}: S5 graph input must be used only in the fragment stage')


def check_dxil(stage, data):
    capabilities.check_dxil('S5', stage, data)
    # PSV0 describes optimized bindings: the compiler can elide an unused
    # constant buffer, but a fragment without its upstream read is not S5.
    tables = [body for tag, body in capabilities.chunks(stage, data) if tag == b'PSV0']
    if len(tables) != 1 or len(tables[0]) < 56:
        raise ValueError(f'{stage}: missing S5 PSV0 table')
    table = tables[0]
    size, = unpack_from('<I', table)
    if size < 48 or size % 4 or size + 8 > len(table) or table[28] != dict(vertex=1, fragment=0)[stage]:
        raise ValueError(f'{stage}: wrong S5 DXIL stage')
    count, = unpack_from('<I', table, size + 4)
    resources = []
    if count:
        if count > 2 or size + 12 > len(table):
            raise ValueError(f'{stage}: invalid S5 DXIL resource header')
        stride, = unpack_from('<I', table, size + 8)
        if stride < 20 or stride % 4 or size + 12 + count * stride > len(table):
            raise ValueError(f'{stage}: incomplete S5 DXIL resource table')
        resources = [unpack_from('<5I', table, size + 12 + i * stride) for i in range(count)]
    # Type, register space, lower and upper slot, resource kind.
    texture = [(3, 0, 0, 0, 2)] if stage == 'fragment' else []
    if sorted(resources) not in (texture, [(2, 0, 0, 0, 13), *texture]):
        raise ValueError(f'{stage}: unexpected S5 DXIL bindings')


def check_spirv(stage, words):
    capabilities.check_spirv('S5', stage, words)
    entries, descriptors, sets, slots, images, fetches = [], [], [], [], [], []
    zeros = set()
    for op, args in capabilities.instructions(stage, words):
        if op == 15:  # OpEntryPoint
            entries.append(args)
        elif op == 25:  # OpTypeImage
            images.append(args)
        elif op in (26, 27):  # OpTypeSampler / OpTypeSampledImage
            raise ValueError('S5 does not permit samplers')
        elif op == 43 and len(args) == 3 and args[2] == 0:  # OpConstant
            zeros.add(args[1])
        elif op == 59 and len(args) >= 3 and args[2] == 0:  # OpVariable UniformConstant
            descriptors.append(args[1])
        elif op == 71 and len(args) == 3 and args[1] in (33, 34):
            (slots if args[1] == 33 else sets).append((args[0], args[2]))
        elif op == 95:  # OpImageFetch
            fetches.append(args)
    if (len(entries) != 1 or len(entries[0]) < 4 or entries[0][2:4] != [0x6e69616d, 0]
            or entries[0][0] != dict(vertex=0, fragment=4)[stage]):
        raise ValueError(f'{stage}: unexpected S5 SPIR-V entry point')
    if (len(descriptors) != int(stage == 'fragment') or len(images) != len(descriptors)
            or sets != slots or slots != [(var, 0) for var in descriptors]
            or len(fetches) != len(descriptors)):
        raise ValueError(f'{stage}: unexpected S5 SPIR-V texture bindings or reads')
    # 2D, non-arrayed, single-sampled, sampled image (not storage), unknown format.
    if images and (len(images[0]) != 8 or images[0][2] != 1 or images[0][4:] != [0, 0, 1, 0]):
        raise ValueError('Unexpected S5 SPIR-V texture shape')
    if fetches and (len(fetches[0]) != 6 or fetches[0][4] != 2 or fetches[0][5] not in zeros):
        raise ValueError('Expected S5 SPIR-V fetch at mip zero')


def compile_stage(folder, compiler, target, stage):
    if target == 'metal':
        return graph_mesh_metal.compile_stage(folder, compiler, stage)
    data = package.compile_stage(folder, compiler, target, stage, WRAPPER, validate_reflection,
                                 check_spirv=check_spirv)
    if target == 'dxil':
        check_dxil(stage, data)
    return data


def build(source, destination, *, target=None):
    if source.suffix != '.slang' or destination.suffix != '.cggraph':
        raise ValueError('Expected a .slang input and a separate .cggraph output')
    files = snapshot(source)
    # Only the wrapper chooses the source coordinate and mip level.
    for path, data in files.items():
        code = re.sub(rb'//[^\r\n]*|/\*.*?\*/', b' ', data, flags=re.S)
        if re.search(rb'\bgraph_source\b', code):
            raise ValueError(f'{path}: reserved S5 graph input name')
    wrapper, targets, ident = WRAPPER, package.TARGETS, None
    if target is not None:
        if target not in mesh.BACKENDS:
            raise ValueError('Expected dx12, vulkan or metal')
        key, ident = mesh.BACKENDS[target]
        if key == 'metal':
            graph_mesh_metal.check_sources(files)
            wrapper, targets = graph_mesh_metal.WRAPPER, {key: graph_mesh_metal.FLAGS}
        else:
            targets = {key: package.TARGETS[key]}
    package.build_snapshot(source.name, files, destination, wrapper=wrapper,
                           include='user_graph_mesh.slang', magic=b'CGGM', parameter_bytes=64,
                           compile_stage=compile_stage, targets=targets, single_target=ident)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('source', type=Path)
    parser.add_argument('-o', '--output', type=Path, required=True)
    parser.add_argument('--target', choices=mesh.BACKENDS, help='Single-backend v2 package; default: dual v1')
    args = parser.parse_args(argv)
    try:
        build(args.source.resolve(), args.output.resolve(), target=args.target)
    except (OSError, ValueError, KeyError) as exc:
        parser.error(str(exc))
    print(args.output)


if __name__ == '__main__':
    main()
