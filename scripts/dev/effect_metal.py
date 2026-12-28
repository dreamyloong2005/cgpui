"""Offline S1 Metal wrapper. The device compiles the two MSL sources separately."""
import json
from pathlib import Path
import re

from metal_bindings import reflected_buffers, source_buffers
from shader_package import MAX_STAGE, STAGES, shared

WRAPPER = Path(__file__).with_name('effects') / 'rectangle_metal.slang'
BUFFERS = {'vertex': ('effect_vertices', 'effect_viewport'), 'fragment': ('effect_uniforms',)}
FLAGS = {stage: [*shared.METAL_FLAGS, f'-DCGPUI_EFFECT_VERTEX={int(stage == "vertex")}']
         for stage in STAGES}
RESERVED = re.compile(rb'\b(?:effect_uniforms|effect_vertices|effect_viewport|CGPUI_EFFECT_VERTEX)\b')


def check_sources(files):
    for name, data in files.items():
        code = re.sub(rb'//[^\r\n]*|/\*.*?\*/', b' ', data, flags=re.S)
        if RESERVED.search(code):
            raise ValueError(f'{name}: reserved S1 Metal transport name')


def validate_reflection(info, stage):
    entries = info['entryPoints']
    if stage not in STAGES or [(e['name'], e['stage']) for e in entries] != [(stage + '_main', stage)]:
        raise ValueError('Unexpected S1 Metal entry point')
    params = info['parameters']
    reflected_buffers(params, BUFFERS[stage])
    if stage == 'fragment':
        fields = params[0]['type']['elementType']['fields']
        layout = [(f['name'], f['binding']['offset'], f['binding']['size']) for f in fields]
        if layout != [('info', 0, 16), ('coverage', 16, 16), ('params', 32, 128)]:
            raise ValueError('Unexpected S1 Metal uniform layout')


def source_bytes(data, stage):
    if not 32 <= len(data) <= MAX_STAGE:
        raise ValueError('Invalid S1 Metal stage size')
    text = data.decode('utf-8')
    attribute = '[[' + stage + ']]'
    pos = text.find(attribute)
    if (stage not in STAGES or not text.startswith('#include <metal_stdlib>') or '\0' in text or pos < 0
            or ' ' + stage + '_main(' not in text[pos:]):
        raise ValueError('Invalid S1 Metal source or stage')
    source_buffers(text, BUFFERS[stage])
    # Align with the other CGEF records. Padding is part of the stage and its checksum.
    return data + b' ' * (-len(data) % 4)


def compile_stage(folder, compiler, stage):
    output = folder / f'{stage}.metal'
    reflection = folder / f'{stage}.metal.json'
    shared.compile_one(compiler, str(folder / WRAPPER.name), stage + '_main', stage,
                       [*FLAGS[stage], '-reflection-json', str(reflection)], output)
    validate_reflection(json.loads(reflection.read_bytes()), stage)
    with output.open('rb') as stream:
        return source_bytes(stream.read(MAX_STAGE + 1), stage)
