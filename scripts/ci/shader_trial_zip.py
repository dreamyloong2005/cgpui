"""In-memory trial only. Never install these entries or feed them to a device."""
from hashlib import sha256
from io import BytesIO
from struct import unpack_from
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo


def offset(data):
    # Magic and version, optional group size and optional v2 target.
    return 8 + 4 * (data[:4] == b'CGCP') + 4 * (unpack_from('<I', data, 4)[0] == 2)


def encode(data, stages, owners):
    # One byte per stage points to the first owning file (one-based, sorted
    # ZIP order), or zero for inline data. Preserve every tag/length/checksum.
    pos = offset(data)
    result = bytearray(b'TRY1' + bytes([len(stages), *owners]) + data[:pos])
    for (_, payload), owner in zip(stages, owners, strict=True):
        result += data[pos:pos + 12]
        pos += 12
        if not owner:
            result += payload
        pos += len(payload)
    if pos != len(data):
        raise ValueError('Trial stage boundaries do not cover the package')
    return result


def restore(body, number, shared):
    # Only decode the archive just produced, without using source bytes,
    # manifests or the encoder's table to reconstruct the programs.
    if body[:4] != b'TRY1' or body[4] not in (2, 3, 4, 6):
        raise ValueError('Invalid trial prefix')
    owners = body[5:5 + body[4]]
    data = body[5 + len(owners):]
    pos = offset(data)
    result = bytearray(data[:pos])
    for owner in owners:
        tag, length = unpack_from('<II', data, pos)
        result += data[pos:pos + 12]
        pos += 12
        if owner:
            payload = shared.get((owner, tag))
            if owner >= number or payload is None or len(payload) != length:
                raise ValueError('Invalid trial reference')
        else:
            payload = data[pos:pos + length]
            shared[number, tag] = payload
            pos += length
        result += payload
    if pos != len(data):
        raise ValueError('Unexpected trial entry size')
    return result


def archive(programs, *, trial=False, reuse=False):
    stream = BytesIO()
    with ZipFile(stream, 'w') as output:
        for name, data, stages, owners in programs:
            item = ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
            item.create_system = 3
            item.external_attr = 0o100644 << 16
            body = encode(data, stages, owners if reuse else [0] * len(stages)) if trial else data
            output.writestr(item, body, compress_type=ZIP_DEFLATED, compresslevel=9)
    stream.seek(0)
    with ZipFile(stream, 'r') as check:
        shared = {}
        for i, (item, program) in enumerate(zip(check.infolist(), programs, strict=True), 1):
            body = check.read(item)
            restored = restore(body, i, shared) if trial else body
            if item.filename != program[0] or restored != program[1]:
                raise ValueError('Trial ZIP did not reproduce the input')
    return stream.getbuffer().nbytes, sha256(stream.getbuffer()).hexdigest()
