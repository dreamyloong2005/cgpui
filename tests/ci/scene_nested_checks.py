"""Independent world-space checks for the two locally authored sails."""
import json
import struct


def check_nested(test, path):
    flat = json.loads((path / 'regatta.gltf').read_bytes())
    root = json.loads((path / 'nested.gltf').read_bytes())
    world = (path / 'regatta.bin').read_bytes()
    local = (path / 'nested.bin').read_bytes()
    for key in ('meshes', 'bufferViews', 'textures', 'images', 'materials', 'samplers'):
        test.assertEqual(root[key], flat[key])
    test.assertEqual(root['scenes'][root['scene']]['nodes'], [0, 3])
    nodes = root['nodes']
    test.assertEqual([node['mesh'] for node in nodes[:5]], list(range(5)))
    test.assertEqual(nodes[3]['children'], [4, 5])
    parent = nodes[5]
    test.assertEqual(parent['children'], [2, 1])
    test.assertEqual(parent['rotation'], [.5] * 4)

    def apply(i, xyz, direction):
        # For these two children both composed bases are orthogonal up
        # to uniform scale. Transform normals as directions and rescale.
        child = nodes[i]
        if 'matrix' in child:
            m = child['matrix']
            v = [sum(m[4*k + j] * xyz[k] for k in range(3)) for j in range(3)]
            t = m[12:15]
        else:
            v = [x * s for x, s in zip(xyz, child['scale'])]
            t = child['translation']
        if not direction:
            v = [x + y for x, y in zip(v, t)]
        x, y, z = (x * s for x, s in zip(v, parent['scale']))
        if direction:
            return (z / i, x / i, y / i)
        return tuple(a + b for a, b in zip((z, x, y), parent['translation']))

    changed = set()
    for i in (1, 2):
        primitive, = root['meshes'][i]['primitives']
        pos = root['accessors'][primitive['attributes']['POSITION']]
        normal = root['accessors'][primitive['attributes']['NORMAL']]
        test.assertEqual((normal['bufferView'], normal['byteOffset']), (pos['bufferView'], 12))
        changed.add(pos['bufferView'])
        view = root['bufferViews'][pos['bufferView']]
        start = view['byteOffset']
        end = start + view['byteLength']
        vertices = list(struct.iter_unpack('<6f', local[start:end]))
        axes = list(zip(*(v[:3] for v in vertices)))
        test.assertEqual(pos['min'], list(map(min, axes)))
        test.assertEqual(pos['max'], list(map(max, axes)))
        expected = list(struct.iter_unpack('<6f', world[start:end]))
        test.assertNotEqual(vertices[0][:3], expected[0][:3])
        test.assertNotEqual(vertices[0][3:], expected[0][3:])
        test.assertEqual([(apply(i, v[:3], False) + apply(i, v[3:], True)) for v in vertices], expected)
        if i == 1:
            idx = root['accessors'][primitive['indices']]
            changed.add(idx['bufferView'])
            elements = root['bufferViews'][idx['bufferView']]
            start = elements['byteOffset']
            end = start + elements['byteLength']
            faces = struct.iter_unpack('<3H', local[start:end])
            test.assertEqual([(a, c, b) for a, b, c in faces], list(struct.iter_unpack('<3H', world[start:end])))
    for i, view in enumerate(root['bufferViews']):
        if i not in changed:
            start = view['byteOffset']
            end = start + view['byteLength']
            test.assertEqual(local[start:end], world[start:end])
