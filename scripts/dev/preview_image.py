"""Export only validated, explicitly requested Progress RGBA8 readbacks."""
from struct import pack
import zlib


def export(path, reply):
    fields = reply.fields
    width, height = int(fields['width']), int(fields['height'])
    encoding = fields['encoding']
    raw = reply.pixels
    if (reply.status != 'ok' or encoding not in ('linear', 'srgb') or min(width, height) < 1
            or 4 * width * height != len(raw) or len(raw) > 16 * 1024 * 1024):
        raise ValueError('Invalid preview image')

    def chunk(tag, data):
        return pack('>I', len(data)) + tag + data + pack('>I', zlib.crc32(tag + data))

    # Preserve readback bytes; signal their transfer function instead of converting twice.
    color = chunk(b'sRGB', b'\0') if encoding == 'srgb' else chunk(b'gAMA', pack('>I', 100000))
    stride = width * 4
    rows = b''.join(b'\0' + raw[i:i + stride] for i in range(0, len(raw), stride))
    with path.open('xb') as stream:
        stream.write(b'\x89PNG\r\n\x1a\n')
        stream.write(chunk(b'IHDR', pack('>IIBBBBB', width, height, 8, 6, 0, 0, 0)))
        stream.write(color)
        stream.write(chunk(b'IDAT', zlib.compress(rows)))
        stream.write(chunk(b'IEND', b''))
