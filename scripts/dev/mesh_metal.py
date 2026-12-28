"""Compile the bounded S3 Metal transport, one MSL source per entry point."""
import json
from pathlib import Path
import re

from metal_bindings import reflected_buffers, reflected_unused, source_buffers
from shader_package import MAX_STAGE, STAGES, shared

WRAPPER = Path(__file__).with_name('effects') / 'mesh_metal.slang'
BUFFERS = {'vertex': ('mesh_vertices', 'mesh_uniforms', 'mesh_layout'), 'fragment': ('mesh_uniforms',)}
FLAGS = {stage: [*shared.METAL_FLAGS, f'-DCGPUI_MESH_VERTEX={int(stage == "vertex")}']
         for stage in STAGES}
RESERVED = re.compile(rb'\b(?:mesh_vertices|mesh_uniforms|mesh_layout|CGPUI_MESH_VERTEX)\b')


def check_sources(files):
    for name, data in files.items():
        code = re.sub(rb'//[^\r\n]*|/\*.*?\*/', b' ', data, flags=re.S)
        if RESERVED.search(code):
            raise ValueError(f'{name}: reserved S3 Metal transport name')


def vector(scalar):
    return dict(kind='vector', elementCount=4, elementType=dict(kind='scalar', scalarType=scalar))


def validate_reflection(info, stage):
    entries = info['entryPoints']
    if stage not in STAGES or [(e['name'], e['stage']) for e in entries] != [(stage + '_main', stage)]:
        raise ValueError('Unexpected S3 Metal entry point')
    params = info['parameters']
    reflected_buffers(params, BUFFERS[stage])
    if stage == 'vertex':
        vertices, uniforms, layout = [p['type'] for p in params]
        if (vertices != dict(kind='resource', baseShape='structuredBuffer',
                             resultType=dict(kind='scalar', scalarType='float32'))
                or layout['kind'] != 'constantBuffer' or layout['elementType'] != vector('uint32')):
            raise ValueError('Unexpected S3 Metal vertex buffer layout')
    else:
        uniforms = params[0]['type']
    fields = uniforms['elementType']['fields']
    if (uniforms['kind'] != 'constantBuffer' or len(fields) != 1 or fields[0]['name'] != 'v'
            or fields[0]['binding'] != dict(kind='uniform', offset=0, size=64, elementStride=16)
            or fields[0]['type'] != dict(kind='array', elementCount=4, elementType=vector('float32'), uniformStride=16)):
        raise ValueError('Expected S3 Metal float4[4] uniform layout')
    # Slang may strip the constant buffer if a mesh function ignores its params.
    return reflected_unused(entries[0], 'mesh_uniforms')


def source_bytes(data, stage, *, unused_uniforms=False):
    if not 32 <= len(data) <= MAX_STAGE:
        raise ValueError('Invalid S3 Metal stage size')
    text = data.decode('utf-8')
    if (stage not in STAGES or not text.startswith('#include <metal_stdlib>') or '\0' in text
            or re.findall(r'\[\[(vertex|fragment|kernel)\]\]', text) != [stage]
            or f' {stage}_main(' not in text.partition(f'[[{stage}]]')[2]):
        raise ValueError('Invalid S3 Metal source or stage')
    source_buffers(text, BUFFERS[stage], optional='mesh_uniforms' if unused_uniforms else None)
    if text.count('[[vertex_id]]') != int(stage == 'vertex'):
        raise ValueError('Unexpected S3 Metal bindings')
    # CGMP stage lengths are word aligned; the checksum includes trailing spaces.
    return data + b' ' * (-len(data) % 4)


def compile_stage(folder, compiler, stage):
    output = folder / f'{stage}.metal'
    reflection = folder / f'{stage}.metal.json'
    shared.compile_one(compiler, str(folder / WRAPPER.name), stage + '_main', stage,
                       [*FLAGS[stage], '-reflection-json', str(reflection)], output)
    unused_uniforms = validate_reflection(json.loads(reflection.read_bytes()), stage)
    with output.open('rb') as stream:
        return source_bytes(stream.read(MAX_STAGE + 1), stage, unused_uniforms=unused_uniforms)
