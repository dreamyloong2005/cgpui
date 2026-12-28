"""Offline S4 Metal stages. Only the validated kernel gets a group-specific symbol."""
import json
from pathlib import Path
import re

from compute_contract import GROUP_SIZES, STAGES, UINT
from metal_bindings import reflected_buffers, source_buffers
from shader_package import MAX_STAGE, shared

WRAPPER = Path(__file__).with_name('effects') / 'compute_metal.slang'
RESERVED = re.compile(rb'\b(?:compute_uniforms|CGPUI_COMPUTE_STAGE|CGPUI_GROUP_SIZE|compute_main_\d+)\b')
BUFFERS = {'compute': ['input_values', 'sums', 'compute_uniforms'],
           'vertex': [], 'fragment': ['results', 'compute_uniforms']}
ATTRIBUTES = {'compute': 'kernel', 'vertex': 'vertex', 'fragment': 'fragment'}
KERNEL = re.compile(r'\[\[kernel\]\]\s+void\s+compute_main\s*\(')


def flags(group_size):
    return {stage: [*shared.METAL_FLAGS, f'-DCGPUI_COMPUTE_STAGE={index}', f'-DCGPUI_GROUP_SIZE={group_size}']
            for index, stage in enumerate(STAGES)}


def kernel_name(group_size):
    if type(group_size) is not int or group_size not in GROUP_SIZES:
        raise ValueError('Unexpected S4 Metal group size')
    return f'compute_main_{group_size}'


def validate_uniforms(uniforms):
    fields = uniforms['elementType']['fields']
    if (uniforms['kind'] != 'constantBuffer'
            or [f['name'] for f in fields] != ['input_count', 'output_count', 'width', 'height', 'user']):
        raise ValueError('Unexpected S4 Metal uniform fields')
    for index, field in enumerate(fields):
        binding = field['binding']
        shape = UINT if index < 4 else dict(kind='vector', elementCount=4, elementType=UINT)
        if (field['type'] != shape or binding['kind'] != 'uniform' or binding['offset'] != index * 4
                or binding['size'] != (4 if index < 4 else 16)):
            raise ValueError('Unexpected S4 Metal uniform layout')


def validate_reflection(info, stage, group_size):
    entries = info['entryPoints']
    if stage not in STAGES or [(e['name'], e['stage']) for e in entries] != [(stage + '_main', stage)]:
        raise ValueError('Unexpected S4 Metal entry point')
    if stage == 'compute' and entries[0].get('threadGroupSize') != [group_size, 1, 1]:
        raise ValueError('Unexpected S4 Metal thread group size')
    params = info.get('parameters', [])
    reflected_buffers(params, BUFFERS[stage])
    for param in params:
        if param['name'] == 'compute_uniforms':
            validate_uniforms(param['type'])
            continue
        shape = dict(kind='resource', baseShape='structuredBuffer', resultType=UINT)
        if param['name'] == 'sums':
            shape['access'] = 'readWrite'
        if param['type'] != shape:
            raise ValueError('Unexpected S4 Metal buffer type or access')


def source_bytes(data, stage, group_size):
    if not 32 <= len(data) <= MAX_STAGE:
        raise ValueError('Invalid S4 Metal stage size')
    text = data.decode('utf-8')
    if (stage not in STAGES or not text.startswith('#include <metal_stdlib>') or '\0' in text
            or re.findall(r'\[\[(kernel|vertex|fragment)\]\]', text) != [ATTRIBUTES[stage]]):
        raise ValueError('Invalid S4 Metal source or stage')
    source_buffers(text, BUFFERS[stage])
    if (text.count('[[vertex_id]]') != int(stage == 'vertex')
            or text.count('[[thread_position_in_grid]]') != int(stage == 'compute')):
        raise ValueError('Unexpected S4 Metal bindings')
    if stage == 'compute':
        if (not KERNEL.search(text) or len(re.findall(r'\bcompute_main\b', text)) != 1
                or re.search(r'\bcompute_main_\d+\s*\(', text)
                or not re.search(r'\batomic_fetch_add_explicit\s*\(', text)):
            raise ValueError('Expected S4 Metal scatter-add kernel')
        # MSL has dispatch-time threadgroup sizes. Export the reflected width
        # in the symbol looked up by the device, never in an advisory comment.
        text = KERNEL.sub(f'[[kernel]] void {kernel_name(group_size)}(', text, count=1)
        data = text.encode('utf-8')
    elif f' {stage}_main(' not in text.partition(f'[[{stage}]]')[2]:
        raise ValueError('Invalid S4 Metal graphics entry point')
    if len(data) > MAX_STAGE:
        raise ValueError('Invalid S4 Metal stage size')
    return data + b' ' * (-len(data) % 4)


def compile_stage(folder, compiler, stage, group_size, options):
    output = folder / f'{stage}.metal'
    reflection = folder / f'{stage}.metal.json'
    shared.compile_one(compiler, str(folder / WRAPPER.name), stage + '_main', stage,
                       [*options, '-reflection-json', str(reflection)], output)
    validate_reflection(json.loads(reflection.read_bytes()), stage, group_size)
    with output.open('rb') as stream:
        return source_bytes(stream.read(MAX_STAGE + 1), stage, group_size)
