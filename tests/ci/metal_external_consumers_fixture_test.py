"""Synthetic external Metal image consumer and non-Apple object isolation."""
from pathlib import Path
import unittest
from unittest.mock import patch

from external_consumers_fixture_test import adapters, graph, offscreen, scene
import metal_consumers_fixture_test as controls
from metal_payloads_fixture_test import macho

EXTERNAL = 'tests-external-metal/lab_metal_external_probe'


class ExternalMetalConsumers(unittest.TestCase):
    def setUp(self):
        self.controls = controls.MetalConsumers()
        self.addCleanup(self.controls.doCleanups)
        self.controls.setUp()
        self.exe = self.controls.bin / EXTERNAL
        self.exe.parent.mkdir()
        self.args = [*self.controls.args, '--external']

    def test_eight_metal_consumers(self):
        self.controls.verify(0)
        self.controls.verify(2, self.args)
        self.exe.write_bytes(macho() + b'blit')
        original = Path.read_bytes
        with patch.object(Path, 'read_bytes', autospec=True, side_effect=original) as reads:
            self.controls.verify(0, self.args)
            paths = [self.controls.bin / name for name in (*self.controls.images, EXTERNAL)]
            self.assertCountEqual([call.args[0] for call in reads.call_args_list], paths)
        for bad in (b'MZ', macho(cpu=0x01000007), macho(kind=6)):
            self.exe.write_bytes(bad)
            self.controls.verify(2, self.args)
        self.controls.verify(0)  # --external is per invocation, not a global inventory mutation.
        self.exe.write_bytes(macho())
        (self.controls.bin / controls.NATIVE).unlink()
        self.controls.verify(2, self.args)

    def test_external_probe_has_no_stage_payloads(self):
        leaks = [*self.controls.sources, *controls.audit.native_payloads().values()]
        for kind in ('scene', 'filter'):
            leaks.extend(controls.stages(kind, require_metal=True).values())
        for stage in leaks:
            self.exe.write_bytes(macho() + stage)
            with self.subTest(stage=stage[:60]):
                self.assertIn('expected 0, found 1', self.controls.verify(1, self.args))


class ExternalMetalLinks(unittest.TestCase):
    def test_external_metal_never_enters_windows_or_linux(self):
        self.assertEqual(scene.PACKAGES['external-metal'], 'src/renderer/external_metal')
        for windows, platform in ((True, 'windows'), (False, 'linux')):
            suffix = '.obj' if windows else '.o'
            consumers = {**offscreen.WITH_GRAPH, offscreen.NATIVE_PROBE: adapters('native', windows),
                         offscreen.EXTERNAL_PROBE: adapters('external', windows),
                         offscreen.PRESSURE_PROBE: adapters('external', windows)}
            text = graph(windows, consumers)
            scene.inventory(text, platform, consumers)
            for line in text.splitlines():
                if not line.startswith('build bin/'):
                    continue
                for owner in ('external-metal', 'native-pass', 'renderer'):
                    source = '__ws/src/renderer/external_metal/external_metal'
                    obj = f'obj/cgpui_{owner}/a1/{source}{suffix}'
                    bad = line.replace('main' + suffix, 'main' + suffix + ' ' + obj)
                    with self.subTest(platform=platform, line=line, owner=owner), self.assertRaises(ValueError):
                        scene.inventory(text.replace(line, bad), platform, consumers)


if __name__ == '__main__':
    unittest.main()
