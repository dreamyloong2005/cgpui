"""Both Metal contract suites must remain discoverable without an Apple SDK."""
from pathlib import Path
import tomllib
import unittest


TESTS = Path(__file__).resolve().parents[1]
PROBE = 'lab_metal_external_probe'
MACOS = 'cfg(os = "macos")'


def member(name):
    return tomllib.loads((TESTS / name / 'mcpp.toml').read_text('utf-8'))


class MetalMembers(unittest.TestCase):
    def test_portable_discovery(self):
        for suite, count in [('native_metal', 3), ('external_metal', 4)]:
            config = member(suite)
            files = config['test']['discover']
            self.assertEqual(len(files), count)
            self.assertCountEqual(files, [path.name for path in (TESTS / suite).glob('*_test.cpp')])
            for row in config.get('target', {}).values():
                self.assertNotIn('test', row)
                for target, override in row.get('targets', {}).items():
                    # An invalid conditional kind makes mcpp fall back to empty tests/**.
                    self.assertIn(target, config['targets'])
                    self.assertEqual(set(override), {'main'})

    def test_only_macos_selects_window_probe(self):
        config = member('external_metal')
        self.assertEqual(config['targets'][PROBE], dict(kind='bin', main='unsupported.cpp'))
        self.assertEqual(config['target'][MACOS]['targets'], {PROBE: dict(main='native.cpp')})
        for platform in ['windows', 'linux', 'macos']:
            apple = platform == 'macos'
            rows = [config, config['target'][MACOS if apple else 'cfg(not(os = "macos"))']]
            files = [file for row in rows for file in row['build']['sources']]
            deps = {name for row in rows for name in row.get('dependencies', {}).get('cgpui', {})}
            self.assertEqual('renderer-metal' in deps, apple)
            self.assertEqual(any(file.endswith('.mm') for file in files), apple)
            self.assertEqual('../../src/renderer/metal/metal_external_batch.cpp' in files, not apple)
            self.assertTrue(set(files).isdisjoint({'native.cpp', 'unsupported.cpp', *config['test']['discover']}))
            for file in [*files, 'native.cpp', 'unsupported.cpp']:
                self.assertTrue((TESTS / 'external_metal' / file).is_file(), file)


if __name__ == '__main__':
    unittest.main()
