"""Reproducible, single-member Studio archives. Names never select extraction paths."""
from hashlib import sha256
from io import BytesIO
import stat
from zipfile import BadZipFile, ZipFile, ZipInfo, ZIP_DEFLATED

from resource_tools.files import measure, validate_path

EPOCH = (1980, 1, 1, 0, 0, 0)


def archive(dest, name, mode, payload):
    validate_path(name)
    if '/' in name or mode not in (0o644, 0o755):
        raise ValueError('Expected a single runtime or symbol file')
    entry = ZipInfo(name, date_time=EPOCH)
    entry.create_system = 3
    entry.external_attr = (stat.S_IFREG | mode) << 16
    with ZipFile(dest, 'x') as package:
        package.writestr(entry, payload, compress_type=ZIP_DEFLATED, compresslevel=9)
    actual = measure(dest.parent, dest.name)
    row = dict(file=name, bytes=len(payload), sha256=sha256(payload).hexdigest(), zip_file=dest.name,
               zip_bytes=actual['size'], zip_sha256=actual['sha256'])
    if recover(dest, row, mode=mode) != payload:
        raise ValueError(f'Unexpected ZIP contents: {dest}')
    return row


def recover(path, row, *, mode=None):
    raw = path.read_bytes()
    if sha256(raw).hexdigest() != row['zip_sha256'] or len(raw) != row.get('zip_bytes', len(raw)):
        raise ValueError('Changed Studio archive')
    try:
        with ZipFile(BytesIO(raw)) as package:
            entries = package.infolist()
            if (len(entries) != 1 or entries[0].filename != row['file']
                    or entries[0].file_size != row['bytes']):
                raise ValueError('Unexpected ZIP contents')
            item = entries[0]
            if mode is not None and (item.date_time != EPOCH or item.create_system != 3
                                     or item.external_attr != (stat.S_IFREG | mode) << 16
                                     or item.compress_type != ZIP_DEFLATED):
                raise ValueError('Unexpected ZIP metadata')
            data = package.read(item)
    except BadZipFile as error:
        raise ValueError(f'Corrupt ZIP: {path}') from error
    if len(data) != row['bytes'] or sha256(data).hexdigest() != row['sha256']:
        raise ValueError('Unpacked Studio ZIP payload mismatch')
    return data


def unpack(archive, row, destination):
    data = recover(archive, row)
    with destination.open('xb') as file:
        file.write(data)
    return data
