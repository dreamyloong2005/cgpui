"""S5 extends the S3 Metal mesh ABI by one sampler-free, fragment-only read."""
import json
from pathlib import Path
import re

import mesh_metal
from mesh_metal import FLAGS, check_sources
from shader_package import MAX_STAGE, shared

WRAPPER = Path(__file__).with_name('effects') / 'graph_mesh_metal.slang'
TEXTURE = b'[[texture(0)]]'


def validate_reflection(info, stage):
    if stage == 'vertex':
        unused = mesh_metal.validate_reflection(info, stage)
        if any(b['name'] == 'graph_source' for b in info['entryPoints'][0].get('bindings', [])):
            raise ValueError('Unexpected S5 Metal vertex texture')
        return unused
    params = info['parameters']
    if stage != 'fragment' or [p['name'] for p in params] != ['mesh_uniforms', 'graph_source']:
        raise ValueError('Unexpected S5 Metal resource bindings')
    unused = mesh_metal.validate_reflection(dict(info, parameters=params[:1]), stage)
    shape = dict(kind='resource', baseShape='texture2D', resultType=mesh_metal.vector('float32'))
    bindings = [dict(kind='shaderResource', index=0), dict(kind='descriptorTableSlot', index=0)]
    if params[1]['type'] != shape or params[1].get('bindings') != bindings:
        raise ValueError('Expected S5 Metal read-only Texture2D<float4> at slot 0')
    uses = [b.get('bindings') for b in info['entryPoints'][0].get('bindings', []) if b['name'] == 'graph_source']
    if uses != [[dict(b, used=1) for b in bindings]]:
        raise ValueError('Missing S5 Metal graph source read')
    return unused


def check_sample_argument(text, fetch):
    # Slang can retain both used=1 and the wrapper's load when the generated
    # mesh_fragment helper never references its second argument. Inspect only
    # that helper, not identifiers from another function or the entry point.
    helpers, _, entry = text.partition('[[fragment]]')
    source = ''.join(entry.split())
    if 'return' + fetch + ';' in source:
        return
    call = re.search(r'(mesh_fragment_\d+)\([^,();]+,\(' + re.escape(fetch) + r'\)(?:,|\))', source)
    if not call:
        raise ValueError('Expected S5 Metal read as the second mesh argument')
    signature = (rf'\bfloat4\s+{call[1]}\s*\(\s*float4\s+\w+\s*,\s*float4\s+(\w+)'
                 r'\s*(?:,[^(){};]+)?\)\s*\{')
    match = re.search(signature, helpers)
    if match:
        depth = 1
        for brace in re.finditer(r'[{}]', helpers[match.end():]):
            depth += 1 if brace[0] == '{' else -1
            if not depth:
                body = helpers[match.end():match.end() + brace.start()]
                if re.search(rf'\b{match[1]}\b', body):
                    return
                break
    raise ValueError('Missing helper or unused S5 Metal sample argument')


def check_read(text):
    # Validate the actual MSL load, not just the declaration. Slang lowers the
    # int3 operand to a temporary and reads its .xy texel and .z mip separately.
    text = re.sub(r'//[^\r\n]*|/\*.*?\*/', ' ', text, flags=re.S)
    texture = re.findall(r'\btexture2d<float, access::sample>\s+(graph_source_\d+)\s+\[\[texture\(0\)\]\]', text)
    position = re.findall(r'\bfloat4\s+(\w+)\s+\[\[position\]\]', text)
    if (len(texture) != 1 or len(position) != 1 or len(re.findall(r'\.\s*read\s*\(', text)) != 1
            or re.search(r'\.\s*(sample\w*|write|gather\w*)\s*\(', text)):
        raise ValueError('Expected one S5 Metal texture read at slot 0')
    source = ''.join(text.split())
    coords = re.findall(r'\bint3\s+(\w+)\s*=\s*int3\(([^;]*)\);', text)
    for name, expr in coords:
        xy = f'uint2({position[0]}.xy)'
        if ''.join(expr.split()) not in (f'int2({xy}),int(0)', f'{xy},int(0)'):
            continue
        fetch = f'({texture[0]}).read(vec<uint,2>((({name})).xy),uint((({name})).z))'
        if fetch in source:
            return check_sample_argument(text, fetch)
    raise ValueError('Expected S5 Metal fragment position and mip zero')


def source_bytes(data, stage, *, unused_uniforms=False):
    if not 32 <= len(data) <= MAX_STAGE:
        raise ValueError('Invalid S5 Metal stage size')
    buffers = data
    if stage == 'fragment':
        check_read(data.decode('utf-8'))
        # Exclude just the checked texture attribute from the S3 buffer-only
        # validation view; preserve the original Slang bytes in the package.
        buffers = data.replace(TEXTURE, b' ' * len(TEXTURE), 1)
    elif re.search(rb'\.\s*(read|sample\w*|write|gather\w*)\s*\(', data):
        raise ValueError('Unexpected S5 Metal vertex texture access')
    checked = mesh_metal.source_bytes(buffers, stage, unused_uniforms=unused_uniforms)
    return data + checked[len(data):]


def compile_stage(folder, compiler, stage):
    output = folder / f'{stage}.metal'
    reflection = folder / f'{stage}.metal.json'
    shared.compile_one(compiler, str(folder / WRAPPER.name), stage + '_main', stage,
                       [*FLAGS[stage], '-reflection-json', str(reflection)], output)
    unused = validate_reflection(json.loads(reflection.read_bytes()), stage)
    with output.open('rb') as stream:
        return source_bytes(stream.read(MAX_STAGE + 1), stage, unused_uniforms=unused)
