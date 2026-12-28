"""Conservative offline feature gates shared by S3 graphics and S4 compute programs."""
from struct import unpack_from


def instructions(stage, words):
    offset = 5
    while offset < len(words):
        count, opcode = divmod(words[offset], 1 << 16)
        if not count or offset + count > len(words):
            raise ValueError(f'{stage}: invalid SPIR-V instruction length')
        yield opcode, words[offset+1:offset+count]
        offset += count


def check_spirv(label, stage, words):
    # spirv-val checks the target version, not CGPUI's VkDevice feature set.
    shader = False
    for opcode, operands in instructions(stage, words):
        if opcode == 10:  # OpExtension, not OpExtInstImport
            raise ValueError(f'{stage}: {label} does not permit OpExtension')
        if opcode == 17:
            capability = operands[0] if len(operands) == 1 else None
            if capability != 1:
                raise ValueError(f'{stage}: {label} only permits OpCapability Shader, got {capability}')
            shader = True
    if not shader:
        raise ValueError(f'{stage}: missing OpCapability Shader')


def chunks(stage, data):
    if len(data) < 32:
        raise ValueError(f'{stage}: incomplete DXIL header')
    count, = unpack_from('<I', data, 28)
    if not count or 32 + count * 4 > len(data):
        raise ValueError(f'{stage}: invalid DXIL chunk count')
    for offset in unpack_from(f'<{count}I', data, 32):
        if offset % 4 or offset < 32 + count * 4 or offset + 8 > len(data):
            raise ValueError(f'{stage}: invalid DXIL chunk offset')
        tag, size = unpack_from('<4sI', data, offset)
        if offset + 8 + size > len(data):
            raise ValueError(f'{stage}: truncated DXIL chunk')
        yield tag, memoryview(data)[offset+8:offset+8+size]


def check_dxil(label, stage, data):
    # Optional Shader Feature Info (SFI0) is a 64-bit requirement mask.
    for tag, body in chunks(stage, data):
        if tag == b'SFI0' and (len(body) != 8 or unpack_from('<Q', body)[0]):
            raise ValueError(f'{stage}: {label} requires an empty DXIL feature mask (SFI0)')
