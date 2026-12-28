"""Procedural sail patterns for the offline glTF model and its GPU probe."""
from struct import iter_unpack, pack
import zlib


def chunk(kind, payload):
    return pack('>I', len(payload)) + kind + payload + pack('>I', zlib.crc32(kind + payload))


def canvas(pattern):
    size = 128
    white, navy, mint, saffron = (252, 248, 231), (27, 100, 223), (7, 221, 146), (255, 189, 54)

    def pixel(x, y):
        if not pattern:
            # Rising sun and two stripes on a blue mainsail.
            if (x - 101) ** 2 + (y - 41) ** 2 < 14 ** 2:
                return saffron
            if 81 <= y + x // 6 < 85 or 90 <= y + x // 6 < 103:
                return white
            return navy
        # The small jib has a broad diagonal green band and a stitched hem.
        if 102 <= y - x // 5 < 106:
            return navy
        if 45 <= y - x // 5 < 85:
            return mint
        return white

    data = bytearray()
    for y in range(size):
        data.append(0)
        for x in range(size):
            data.extend(pixel(x, y))
    header = pack('>IIBBBBB', size, size, 8, 2, 0, 0, 0)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) +
            chunk(b'IDAT', zlib.compress(data, 9)) + chunk(b'IEND', b''))


def decorate(root, payload):
    """Add two independent PNG textures and planar UVs to a fresh boat."""
    data = bytearray(payload)
    views = root['bufferViews']

    def view(blob, **args):
        data.extend(b'\0' * (-len(data) % 4))
        views.append(dict(buffer=0, byteOffset=len(data), byteLength=len(blob), **args))
        data.extend(blob)
        return len(views) - 1

    root['images'], root['textures'] = [], []
    root['samplers'] = [dict(magFilter=9729, minFilter=9729, wrapS=33071, wrapT=33071)]
    for i in range(2):
        material = root['materials'][i + 1]['pbrMetallicRoughness']
        material.update(baseColorTexture=dict(index=i), baseColorFactor=[1, 1, 1, 1])
        root['images'].append(dict(mimeType='image/png', bufferView=view(canvas(i))))
        root['textures'].append(dict(sampler=0, source=i))
        attrs = root['meshes'][i + 1]['primitives'][0]['attributes']
        pos = root['accessors'][attrs['POSITION']]
        vertices = views[pos['bufferView']]
        start = vertices['byteOffset']
        points = iter_unpack('<3f12x', payload[start:start + vertices['byteLength']])
        x0, y0, _ = pos['min']
        x1, y1, _ = pos['max']
        uv = b''.join(pack('<2f', (x - x0) / (x1 - x0), (y1 - y) / (y1 - y0)) for x, y, _ in points)
        attrs['TEXCOORD_0'] = len(root['accessors'])
        root['accessors'].append(dict(bufferView=view(uv, target=34962), componentType=5126,
                                      count=pos['count'], type='VEC2'))
    root['buffers'][0]['byteLength'] = len(data)
    return root, bytes(data)
