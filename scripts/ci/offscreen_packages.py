"""Read the bounded external S1/S3/S4/S5 envelopes without loading any shader."""
from struct import unpack_from
from offscreen_metal import METAL_COMPUTE, METAL_GRAPHICS, check_metal_stage
from offscreen_reader import read_envelope

MAX_STAGE = 1024 * 1024
FORMATS = {'.cgeffect': b'CGEF', '.cgmesh': b'CGMP', '.cgcompute': b'CGCP', '.cggraph': b'CGGM'}
MESH_STAGES = ('dx_vs', 'dx_ps', 'vk_vs', 'vk_ps')
COMPUTE_STAGES = ('dx_cs', 'dx_vs', 'dx_ps', 'vk_cs', 'vk_vs', 'vk_ps')


def checksum(data):
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return value


def external_payloads(package, magic, names):
    """Return only stored stages. Names always describe the complete v1 tag table."""
    with package.open('rb') as stream:
        return read_payloads(stream, package, magic, names)[1]


def read_payloads(stream, package, magic, names=None):
    offset, table = (12, COMPUTE_STAGES) if magic == b'CGCP' else (8, MESH_STAGES)
    names = table if names is None else names
    if magic not in FORMATS.values() or len(names) != len(table) or len(set(names)) != len(names):
        raise ValueError('Unsupported offscreen package or stage table')
    limit = offset + len(names) * (12 + MAX_STAGE)
    data = read_envelope(stream, limit)
    if not offset <= len(data) <= limit or data[:4] != magic:
        raise ValueError(f'{package}: expected a bounded {magic.decode()} package')
    version, = unpack_from('<I', data, 4)
    if magic == b'CGCP' and unpack_from('<I', data, 8)[0] not in (32, 64, 128):
        raise ValueError(f'{package}: invalid group size')
    first = 0
    if version == 2:
        if len(data) < offset + 4:
            raise ValueError(f'{package}: missing target')
        target, = unpack_from('<I', data, offset)
        offset += 4
        if target not in (1, 2, 3):
            raise ValueError(f'{package}: invalid target')
        half = len(names) // 2
        first = (target - 1) * half
        metal = METAL_COMPUTE if magic == b'CGCP' else METAL_GRAPHICS
        names = metal if target == 3 else names[first:first + half]
    elif version != 1:
        raise ValueError(f'{package}: unsupported version')
    stages = {}
    for index, name in enumerate(names, start=first + 1):
        if offset + 12 > len(data):
            raise ValueError(f'{package}: incomplete stage table')
        tag, size, expected = unpack_from('<III', data, offset)
        offset += 12
        if tag != index or size % 4 or not 32 <= size <= MAX_STAGE or offset + size > len(data):
            raise ValueError(f'{package}: invalid {name} payload')
        stages[name] = data[offset:offset + size]
        if checksum(stages[name]) != expected:
            raise ValueError(f'{package}: {name} checksum mismatch')
        offset += size
    if offset != len(data):
        raise ValueError(f'{package}: trailing data')
    return data, stages


def checked_program(stream, package, magic):
    """Check outer device containers. The runtime still validates the stage models."""
    data, stages = read_payloads(stream, package, magic)
    group = unpack_from('<I', data, 8)[0] if magic == b'CGCP' else None
    for name, stage in stages.items():
        if name.startswith('dx_'):
            if stage[:4] != b'DXBC' or unpack_from('<I', stage, 24)[0] != len(stage):
                raise ValueError(f'{package}: invalid DXIL container in {name}')
        elif name.startswith('msl_'):
            check_metal_stage(stage, name, package, group, magic)
        elif unpack_from('<II', stage) != (0x07230203, 0x00010300):
            raise ValueError(f'{package}: expected SPIR-V 1.3 in {name}')
    return data, stages
