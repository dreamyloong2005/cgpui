"""Package a trusted Slang rectangle effect; Slang runs only on the build host."""
import argparse
from pathlib import Path

from effect_sources import snapshot
import effect_metal
import shader_capabilities
import shader_package as package
from shader_package import MAX_STAGE, TARGETS, checksum, shared  # S1 tool API

WRAPPER = Path(__file__).with_name('effects') / 'rectangle.slang'
BACKENDS = {'dx12': ('dxil', 1), 'vulkan': ('spirv', 2), 'metal': ('metal', 3)}


def validate_reflection(info, target, stage):
    fields = package.push_fields(info, target, stage, 'S1')
    if len(fields) != 1 or fields[0]['binding']['size'] != 8:
        raise ValueError('Unexpected framebuffer push constant layout')


def compile_stage(folder, compiler, target, stage):
    return package.compile_stage(folder, compiler, target, stage, WRAPPER, validate_reflection)


def compile_target(folder, compiler, target, stage):
    if target == 'metal':
        return effect_metal.compile_stage(folder, compiler, stage)
    # Single-backend S1 uses the same conservative feature set as S3.
    data = package.compile_stage(folder, compiler, target, stage, WRAPPER, validate_reflection,
                                 check_spirv=lambda s, words: shader_capabilities.check_spirv('S1', s, words))
    if target == 'dxil':
        shader_capabilities.check_dxil('S1', stage, data)
    return data


def build(source, destination, *, target=None):
    if source.suffix != '.slang' or destination.suffix != '.cgeffect':
        raise ValueError('Expected a .slang input and a separate .cgeffect output')
    build_snapshot(source.name, snapshot(source), destination, target=target)


def build_snapshot(name, files, destination, *, target=None):
    wrapper, targets, ident = WRAPPER, TARGETS, None
    if target is not None:
        if target not in BACKENDS:
            raise ValueError('Expected dx12, vulkan or metal')
        key, ident = BACKENDS[target]
        if key == 'metal':
            effect_metal.check_sources(files)
            wrapper, targets = effect_metal.WRAPPER, {key: effect_metal.FLAGS}
        else:
            targets = {key: TARGETS[key]}
    package.build_snapshot(name, files, destination, wrapper=wrapper, include='user_effect.slang',
                           magic=b'CGEF', parameter_bytes=128, targets=targets, single_target=ident,
                           compile_stage=compile_stage if target is None else compile_target)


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
