"""Validate the exact per-stage Metal options emitted by the S3-S5 v2 packers."""
from offscreen_metal import METAL_COMPUTE, METAL_GRAPHICS

OPTIONS = ['-target', 'metal', '-O2', '-line-directive-mode', 'none']


def metal_options(meta, stages, group):
    slots = METAL_COMPUTE if group else METAL_GRAPHICS
    if tuple(stages) != slots or type(meta.get('target_id')) is not int or meta['target_id'] != 3:
        raise ValueError('expected a direct Metal v2 program and receipt')
    names = ('compute', 'vertex', 'fragment') if group else ('vertex', 'fragment')
    flags = {}
    for index, name in enumerate(names):
        if group:
            defines = [f'-DCGPUI_COMPUTE_STAGE={index}', f'-DCGPUI_GROUP_SIZE={group}']
        else:
            defines = [f'-DCGPUI_MESH_VERTEX={int(name == "vertex")}']
        flags[name] = [*OPTIONS, *defines]
    if meta.get('flags') != {'metal': flags}:
        raise ValueError('invalid Metal target, stage or group flags')
    return {slot: tuple(flags[name]) for slot, name in zip(slots, names, strict=True)}
