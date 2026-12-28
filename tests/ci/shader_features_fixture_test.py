"""Verify the actual embedded Vulkan modules, even without a local shader toolchain."""
from pathlib import Path
import re
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/dev'))
from compile_shaders import VULKAN, check_device_features


class ShaderFeatures(unittest.TestCase):
    def test_embedded_modules(self):
        for pipeline, stages in VULKAN.items():
            path = ROOT / f'src/renderer/vulkan/generated/{pipeline}_spirv.inc'
            text = path.read_text(encoding='utf-8')
            for name, *_ in stages:
                with self.subTest(stage=name):
                    match = re.search(rf'\b{name}\{{([^}}]+)\}};', text)
                    self.assertIsNotNone(match)
                    words = [int(w, 16) for w in re.findall(r'0x([0-9a-fA-F]+)U', match[1])]
                    self.assertEqual(words[0], 0x07230203)
                    check_device_features(name, words)

    def test_instructions_not_literals(self):
        check_device_features('literal', [0] * 5 + [0x30000, 0x20011, 4427])
        with self.assertRaisesRegex(ValueError, 'DrawParameters'):
            check_device_features('capability', [0] * 5 + [0x20011, 4427])
        for bad in ([0], [0x20011]):
            with self.assertRaisesRegex(ValueError, 'length'):
                check_device_features('invalid', [0] * 5 + bad)


if __name__ == '__main__':
    unittest.main()
