"""Package trusted Slang scatter-add and display functions for the experimental S4 pipeline."""
import argparse
from functools import partial
from pathlib import Path
import re

import compute_contract as contract
import compute_metal
from effect_sources import snapshot
import shader_package as package

WRAPPER = Path(__file__).with_name('effects') / 'compute.slang'
BACKENDS = {'dx12': ('dxil', 1), 'vulkan': ('spirv', 2), 'metal': ('metal', 3)}


def compile_stage(folder, compiler, target, stage, *, group_size, targets):
    if target == 'metal':
        return compute_metal.compile_stage(folder, compiler, stage, group_size, targets[target][stage])
    data = package.compile_stage(
        folder, compiler, target, stage, WRAPPER,
        partial(contract.validate_reflection, group_size=group_size),
        check_spirv=partial(contract.check_spirv, group_size=group_size), targets=targets)
    if target == 'dxil':
        contract.check_dxil(stage, data, group_size)
    return data


def build(source, destination, group_size=64, *, target=None):
    if source.suffix != '.slang' or destination.suffix != '.cgcompute':
        raise ValueError('Expected a .slang input and a separate .cgcompute output')
    if type(group_size) is not int or group_size not in contract.GROUP_SIZES:
        raise ValueError('Expected S4 group size 32, 64 or 128')
    if target is not None and target not in BACKENDS:
        raise ValueError('Expected dx12, vulkan or metal')
    files = snapshot(source)
    # Unqualified access to wrapper globals would bypass the bounds checks.
    for path, data in files.items():
        code = re.sub(rb'//[^\r\n]*|/\*.*?\*/', b' ', data, flags=re.S)
        if re.search(rb'\b(?:input_values|sums|results)\b', code):
            raise ValueError(f'{path}: reserved S4 storage buffer name')
        if target == 'metal' and compute_metal.RESERVED.search(code):
            raise ValueError(f'{path}: reserved S4 Metal transport name')
    targets = {key: [*flags, f'-DCGPUI_GROUP_SIZE={group_size}'] for key, flags in package.TARGETS.items()}
    wrapper, ident, entries = WRAPPER, None, None
    if target is not None:
        key, ident = BACKENDS[target]
        if key == 'metal':
            wrapper, targets = compute_metal.WRAPPER, {key: compute_metal.flags(group_size)}
            entries = {'compute': compute_metal.kernel_name(group_size)}
        else:
            targets = {key: targets[key]}
    package.build_snapshot(
        source.name, files, destination, wrapper=wrapper, include='user_compute.slang',
        magic=b'CGCP', parameter_bytes=32, stages=contract.STAGES, targets=targets, group_size=group_size,
        single_target=ident, entry_names=entries,
        compile_stage=partial(compile_stage, group_size=group_size, targets=targets))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('source', type=Path)
    parser.add_argument('-o', '--output', type=Path, required=True)
    parser.add_argument('--group-size', type=int, choices=contract.GROUP_SIZES, default=64)
    parser.add_argument('--target', choices=BACKENDS, help='Single-backend v2 package; default: dual v1')
    args = parser.parse_args(argv)
    try:
        build(args.source.resolve(), args.output.resolve(), args.group_size, target=args.target)
    except (OSError, ValueError, KeyError) as exc:
        parser.error(str(exc))
    print(args.output)


if __name__ == '__main__':
    main()
