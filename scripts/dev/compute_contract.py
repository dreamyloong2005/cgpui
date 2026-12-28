"""S4 reflection and final binary checks. Trusted code only, not a shader sandbox."""
from struct import unpack_from

import shader_capabilities as capabilities

GROUP_SIZES = (32, 64, 128)
STAGES = ('compute', 'vertex', 'fragment')
SLOTS = {'compute': (0, 1), 'vertex': (), 'fragment': (2,)}
BUFFERS = ('input_values', 'sums', 'results')
UINT = dict(kind='scalar', scalarType='uint32')
FLOAT4 = dict(kind='vector', elementCount=4, elementType=dict(kind='scalar', scalarType='float32'))


def validate_reflection(info, target, stage, group_size):
    entries = info['entryPoints']
    if (target not in ('dxil', 'spirv') or stage not in STAGES or group_size not in GROUP_SIZES
            or [(e['name'], e['stage']) for e in entries] != [(stage + '_main', stage)]):
        raise ValueError('Unexpected S4 entry point or group size')
    params = info['parameters']
    if [p['name'] for p in params] != ['push_constants', *BUFFERS]:
        raise ValueError('Unexpected S4 resource bindings')
    constant = 'pushConstantBuffer' if target == 'spirv' else 'constantBuffer'
    if params[0]['binding'] != dict(kind=constant, index=0):
        raise ValueError('Expected S4 constants at b0')
    fields = params[0]['type']['elementType']['fields']
    if [f['name'] for f in fields] != ['input_count', 'output_count', 'width', 'height', 'user']:
        raise ValueError('Unexpected S4 constant fields')
    for i, field in enumerate(fields):
        scalar = i < 4
        expected = UINT if scalar else dict(kind='vector', elementCount=4, elementType=UINT)
        binding = dict(kind='uniform', offset=i*4, size=4 if scalar else 16, elementStride=0 if scalar else 4)
        if field['type'] != expected or field['binding'] != binding:
            raise ValueError('Unexpected S4 constant layout')

    entry = entries[0]
    for slot, buffer in enumerate(params[1:]):
        kind, idx = (('descriptorTableSlot', slot) if target == 'spirv' else
                     [('shaderResource', 0), ('unorderedAccess', 0), ('shaderResource', 1)][slot])
        shape = dict(kind='resource', baseShape='structuredBuffer', resultType=UINT)
        if slot == 1:
            shape['access'] = 'readWrite'
        binding = dict(kind=kind, index=idx)
        if buffer['binding'] != binding or buffer['type'] != shape:
            raise ValueError(f'{stage}: unexpected S4 buffer shape, slot or access')
        usage = [b for b in entry['bindings'] if b['name'] == buffer['name']]
        if len(usage) != 1 or usage[0]['binding'] != dict(binding, used=int(slot in SLOTS[stage])):
            raise ValueError(f'{stage}: unexpected S4 buffer usage')
    inputs = entry['parameters']
    if stage == 'compute':
        semantic, shape = 'SV_DISPATCHTHREADID', dict(kind='vector', elementCount=3, elementType=UINT)
        if entry.get('threadGroupSize') != [group_size, 1, 1]:
            raise ValueError('Unexpected S4 thread group size')
    elif stage == 'vertex':
        semantic, shape = ('SV_VERTEXID' if target == 'dxil' else 'SV_VULKANVERTEXID'), UINT
    else:
        semantic, shape = 'SV_POSITION', FLOAT4
    if len(inputs) != 1 or inputs[0]['semanticName'] != semantic or inputs[0]['type'] != shape:
        raise ValueError(f'{stage}: unexpected S4 input')
    if stage != 'compute':
        output = entry['result']
        if (output['type'] != FLOAT4 or output.get('semanticIndex', 0) != 0 or
                output['semanticName'] != ('SV_POSITION' if stage == 'vertex' else 'SV_TARGET')):
            raise ValueError(f'{stage}: unexpected S4 output')


def check_dxil(stage, data, group_size):
    capabilities.check_dxil('S4', stage, data)
    # The DXIL validator's PSV0 records describe the optimized shader, not
    # the source declarations. Require the real b0, t0/u0 or t1 slots.
    tables = [body for tag, body in capabilities.chunks(stage, data) if tag == b'PSV0']
    if len(tables) != 1 or len(tables[0]) < 56:
        raise ValueError(f'{stage}: missing S4 PSV0 table')
    table = tables[0]
    size, = unpack_from('<I', table)
    if size < 48 or size % 4 or size + 8 > len(table) or table[28] != dict(compute=5, vertex=1, fragment=0)[stage]:
        raise ValueError(f'{stage}: wrong S4 DXIL stage')
    if stage == 'compute' and unpack_from('<III', table, 40) != (group_size, 1, 1):
        raise ValueError('Unexpected S4 DXIL thread group size')
    # (type, space, lower register, upper register); CBV, structured SRV/UAV.
    specs = [(5, 0, 0, 0), (8, 0, 0, 0), (5, 0, 1, 1)]
    expected = [(2, 0, 0, 0)] if stage != 'vertex' else []
    expected.extend(specs[i] for i in SLOTS[stage])
    count, = unpack_from('<I', table, size+4)
    if count != len(expected):
        raise ValueError(f'{stage}: wrong S4 DXIL resource count')
    if count:
        if size + 12 > len(table):
            raise ValueError('Incomplete S4 DXIL resource header')
        stride, = unpack_from('<I', table, size+8)
        if stride < 16 or stride % 4 or size + 12 + stride * count > len(table):
            raise ValueError('Incomplete S4 DXIL resource table')
        records = [unpack_from('<4I', table, size+12+i*stride) for i in range(count)]
        if sorted(records) != sorted(expected):
            raise ValueError(f'{stage}: wrong S4 DXIL resource registers')


def check_spirv(stage, words, group_size):
    capabilities.check_spirv('S4', stage, words)
    entries, sizes, slots, sets, readonly = [], [], {}, {}, set()
    push = 0
    for op, args in capabilities.instructions(stage, words):
        if op == 15:  # OpEntryPoint
            entries.append(args)
        elif op == 16 and len(args) >= 2 and args[1] == 17:  # OpExecutionMode LocalSize
            sizes.append(args)
        elif op == 59 and len(args) >= 3 and args[2] == 9:  # OpVariable PushConstant
            push += 1
        elif op == 71 and len(args) >= 2:  # OpDecorate
            if args[1] == 24:
                readonly.add(args[0])
            elif args[1] in (33, 34) and len(args) == 3:
                (slots if args[1] == 33 else sets)[args[0]] = args[2]
    if (len(entries) != 1 or len(entries[0]) < 4 or entries[0][2:4] != [0x6e69616d, 0]
            or entries[0][0] != dict(compute=5, vertex=0, fragment=4)[stage]):
        raise ValueError(f'{stage}: unexpected S4 SPIR-V entry point')
    if sizes != ([[entries[0][1], 17, group_size, 1, 1]] if stage == 'compute' else []):
        raise ValueError(f'{stage}: unexpected S4 SPIR-V local size')
    if (push != int(stage != 'vertex') or sorted(slots.values()) != list(SLOTS[stage])
            or sets != dict.fromkeys(slots, 0)
            or any((var in readonly) != (slot != 1) for var, slot in slots.items())):
        raise ValueError(f'{stage}: unexpected S4 SPIR-V storage slots or access')
