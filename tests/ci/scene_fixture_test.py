"""Read both offline boat encodings independently of the writer and the GPU."""
import json
import math
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
import zlib

if __package__:
    from .scene_nested_checks import check_nested
else:
    from scene_nested_checks import check_nested


WRITER = Path(__file__).resolve().parents[2] / 'scripts/dev/scene_fixture.py'


class SceneFixtureTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        work = TemporaryDirectory()
        cls.addClassCleanup(work.cleanup)
        cls.root = Path(work.name) / 'boat'
        cls.cmd = [sys.executable, '-B', str(WRITER), str(cls.root)]
        subprocess.run(cls.cmd, check=True, capture_output=True, timeout=15)

    def test_no_overwrite(self):
        other = self.root.parent / 'existing'
        other.mkdir()
        marker = other / 'boat.glb'
        marker.write_bytes(b'original')
        result = subprocess.run([*self.cmd[:-1], str(other)], capture_output=True, timeout=15)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(list(other.iterdir()), [marker])
        self.assertEqual(marker.read_bytes(), b'original')

    def test_encodings_agree(self):
        for stem in ('boat', 'regatta', 'nested'):
            with self.subTest(stem=stem):
                self.check_pair(stem)

    def check_pair(self, stem):
        data = (self.root / (stem + '.glb')).read_bytes()
        self.assertEqual(struct.unpack_from('<4sII', data), (b'glTF', 2, len(data)))
        length, tag = struct.unpack_from('<I4s', data, 12)
        self.assertEqual((tag, length % 4), (b'JSON', 0))
        doc = json.loads(data[20:20 + length])
        external = json.loads((self.root / (stem + '.gltf')).read_bytes())
        self.assertEqual(external['buffers'][0].pop('uri'), stem + '.bin')
        self.assertEqual(doc, external)
        binary = (self.root / (stem + '.bin')).read_bytes()
        self.assertEqual(doc['buffers'], [{'byteLength': len(binary)}])
        size, tag = struct.unpack_from('<I4s', data, 20 + length)
        self.assertEqual((tag, size % 4, size + 28 + length), (b'BIN\0', 0, len(data)))
        self.assertEqual(data[28 + length:], binary + b'\0' * (-len(binary) % 4))

    def test_nested(self):
        check_nested(self, self.root)

    def test_patterns(self):
        doc = json.loads((self.root / 'regatta.gltf').read_bytes())
        data = (self.root / 'regatta.bin').read_bytes()

        def view(i):
            item = doc['bufferViews'][i]
            self.assertEqual(item['byteOffset'] % 4, 0)
            return data[item['byteOffset']:][:item['byteLength']]

        self.assertEqual(doc['samplers'], [dict(magFilter=9729, minFilter=9729, wrapS=33071, wrapT=33071)])
        self.assertEqual(len(doc['images']), 2)
        for index, checks in enumerate((
                [(101, 41, (255, 189, 54)), (109, 59, (27, 100, 223)), (109, 78, (252, 248, 231))],
                [(56, 76, (7, 221, 146)), (60, 115, (27, 100, 223))])):
            prim, = doc['meshes'][index + 1]['primitives']
            pbr = doc['materials'][prim['material']]['pbrMetallicRoughness']
            self.assertEqual(pbr['baseColorTexture'], {'index': index})
            self.assertEqual(doc['textures'][index], {'source': index, 'sampler': 0})
            image = doc['images'][index]
            self.assertEqual(image['mimeType'], 'image/png')
            png = view(image['bufferView'])
            self.assertEqual(png[:8], b'\x89PNG\r\n\x1a\n')
            pos = 8
            for kind in (b'IHDR', b'IDAT', b'IEND'):
                length, tag = struct.unpack_from('>I4s', png, pos)
                self.assertEqual(tag, kind)
                content = png[pos + 8:pos + 8 + length]
                self.assertEqual(zlib.crc32(tag + content), struct.unpack_from('>I', png, pos + 8 + length)[0])
                pos += length + 12
                if tag == b'IHDR':
                    self.assertEqual(struct.unpack('>IIBBBBB', content), (128, 128, 8, 2, 0, 0, 0))
                if tag == b'IDAT':
                    pixels = zlib.decompress(content)
                    self.assertEqual(len(pixels), 128 * 385)
                    self.assertFalse(any(pixels[::385]))
                    for x, y, rgb in checks:
                        offset = 385 * y + 1 + x * 3
                        self.assertEqual(tuple(pixels[offset:offset + 3]), rgb)
            self.assertEqual(pos, len(png))
            uv = doc['accessors'][prim['attributes']['TEXCOORD_0']]
            self.assertEqual((uv['type'], uv['componentType']), ('VEC2', 5126))
            points = list(struct.iter_unpack('<2f', view(uv['bufferView'])))
            self.assertEqual(len(points), doc['accessors'][prim['attributes']['POSITION']]['count'])
            for axis in zip(*points):
                self.assertEqual((min(axis), max(axis)), (0, 1))

    def test_meshes(self):
        doc = json.loads((self.root / 'boat.gltf').read_bytes())
        data = (self.root / 'boat.bin').read_bytes()
        self.assertEqual(doc['asset']['version'], '2.0')
        self.assertEqual(doc['scenes'][doc['scene']]['nodes'], list(range(5)))
        self.assertEqual(doc['nodes'], [{'mesh': i} for i in range(5)])
        self.assertEqual(len(doc['meshes']), 5)
        vertex_count = triangle_count = 0
        for i, mesh in enumerate(doc['meshes']):
            primitive, = mesh['primitives']
            self.assertEqual((primitive['mode'], primitive['material']), (4, i))
            color = doc['materials'][i]['pbrMetallicRoughness']['baseColorFactor']
            self.assertEqual(color[3], 1)
            self.assertTrue(all(0 <= channel <= 1 for channel in color))
            position = doc['accessors'][primitive['attributes']['POSITION']]
            normal = doc['accessors'][primitive['attributes']['NORMAL']]
            index = doc['accessors'][primitive['indices']]
            self.assertEqual((position['type'], position['componentType']), ('VEC3', 5126))
            self.assertEqual((normal['type'], normal['componentType']), ('VEC3', 5126))
            self.assertEqual(normal['bufferView'], position['bufferView'])
            self.assertEqual((position.get('byteOffset', 0), normal['byteOffset']), (0, 12))
            attributes = doc['bufferViews'][position['bufferView']]
            self.assertEqual((attributes['byteStride'], attributes['byteOffset'] % 4), (24, 0))
            start = attributes['byteOffset']
            items = list(struct.iter_unpack('<6f', data[start:start + attributes['byteLength']]))
            self.assertEqual(len(items), position['count'])
            self.assertEqual(len(items), normal['count'])
            vertex_count += len(items)
            coords = list(zip(*(v[:3] for v in items)))
            self.assertEqual(position['min'], list(map(min, coords)))
            self.assertEqual(position['max'], list(map(max, coords)))
            for v in items:
                self.assertTrue(all(map(math.isfinite, v)))
                self.assertAlmostEqual(math.hypot(*v[3:]), 1, places=5)
            self.assertEqual((index['type'], index['componentType']), ('SCALAR', 5123))
            elements = doc['bufferViews'][index['bufferView']]
            start = elements['byteOffset']
            self.assertEqual((start % 2, elements['byteLength']), (0, index['count'] * 2))
            triangles = list(struct.iter_unpack('<3H', data[start:start + elements['byteLength']]))
            self.assertEqual({j for tri in triangles for j in tri}, set(range(len(items))))
            self.assertTrue(all(len(set(tri)) == 3 for tri in triangles))
            triangle_count += len(triangles)
        self.assertEqual((vertex_count, triangle_count), (138, 54))


if __name__ == '__main__':
    unittest.main()
