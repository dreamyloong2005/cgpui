"""Re-express the textured boat in mast-relative sail coordinates."""
from struct import iter_unpack, pack_into, unpack_from


def nest(root, payload):
    """Convert a fresh regatta in place. UVs, images and mesh IDs stay fixed."""
    nodes = root['nodes']
    root['scenes'][0]['nodes'] = [0, 3]
    nodes[3]['children'] = [4, 5]  # Mast carries the pennant and both sails.
    # The parent rotates (x,y,z) to (z,x,y) after non-uniform scaling.
    nodes.append(dict(name='Sails', children=[2, 1], rotation=[.5, .5, .5, .5],
                      translation=[-.125, 2, 3], scale=[2, .5, 1]))
    nodes[1].update(translation=[-1, -6, 0], scale=[-.5, 2, 1])
    nodes[2].update(matrix=[0, 4, 0, 0, 0, 0, 2, 0, 1, 0, 0, 0, -1, -6, 17/128, 1])

    data = bytearray(payload)
    for i in (1, 2):
        primitive, = root['meshes'][i]['primitives']
        pos = root['accessors'][primitive['attributes']['POSITION']]
        view = root['bufferViews'][pos['bufferView']]
        start = view['byteOffset']
        end = start + view['byteLength']
        for offset in range(start, end, view['byteStride']):
            x, y, z, a, b, c = unpack_from('<6f', payload, offset)
            # Invert each composed transform. Dyadic offsets towards zero
            # and powers of two keep world positions exact in binary32.
            if i == 1:
                local = (-y, z, x + .125, -b, c, a)
            else:
                local = (z / 2, (x - 1/128) / 2, y / 2, c, a, b)
            pack_into('<6f', data, offset, *local)
        axes = list(zip(*iter_unpack('<3f12x', data[start:end])))
        pos.update(min=list(map(min, axes)), max=list(map(max, axes)))
        if i == 1:  # The mainsail's world basis reverses winding.
            index = root['accessors'][primitive['indices']]
            elements = root['bufferViews'][index['bufferView']]
            start = elements['byteOffset']
            for offset in range(start, start + elements['byteLength'], 6):
                a, b, c = unpack_from('<3H', payload, offset)
                pack_into('<3H', data, offset, a, c, b)
    return root, bytes(data)
