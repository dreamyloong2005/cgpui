"""Optional S2 and G1 must not pull one another's stages into the consumer."""
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import check_scene_shader_payloads as shaders


class FilterPayloads(unittest.TestCase):
    def verify(self, platform, header):
        def stages(pack):
            return [data for name, data in shaders.payloads(pack).items()
                    if platform == 'windows' or name.endswith('_spirv')]

        with TemporaryDirectory() as directory, redirect_stdout(StringIO()):
            scene, plain, effect = (Path(directory) / kind for kind in ('scene', 'plain', 'filter'))
            args = ['--platform', platform, '--scene', str(scene), '--plain', str(plain),
                    '--filter', str(effect)]
            g1 = b''.join(stages('scene'))
            first, *rest = stages('filter')
            s2 = first + b''.join(rest)
            plain.write_bytes(header)
            scene.write_bytes(header + g1)
            effect.write_bytes(header + s2)
            self.assertEqual(shaders.main(args), 0)
            for broken in (first, s2 + first, s2 + g1, g1):
                effect.write_bytes(header + broken)
                self.assertEqual(shaders.main(args), 1)
            effect.write_bytes(header + s2)
            for control in (plain, scene):
                original = control.read_bytes()
                control.write_bytes(original + first)
                self.assertEqual(shaders.main(args), 1)
                control.write_bytes(original)

    def test_pe(self):
        self.verify('windows', b'MZ' + bytes(58) + (64).to_bytes(4, 'little') + b'PE\0\0')

    def test_elf(self):
        self.verify('linux', b'\x7fELF\x02\x01' + bytes(100))


if __name__ == '__main__':
    unittest.main()
