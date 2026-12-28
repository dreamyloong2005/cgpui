"""S6 imported images share native-pass, never the inline recording adapters."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from scene_consumers_fixture_test import graph, scene
from offscreen_consumers_fixture_test import binaries, encode
import check_offscreen_consumers as offscreen

PROBE = 'tests-external-image/lab_external_image'
PRESSURE = 'tests-external-image/lab_external_pressure'
PLATFORMS = ((True, 'windows'), (False, 'linux'))


def adapters(kind, windows):
    result = ('native-pass', kind + '-vulkan')
    return (*result, kind + '-dx12') if windows else result


class ExternalConsumers(unittest.TestCase):
    def test_external_requires_native(self):
        for windows, platform in PLATFORMS:
            with self.subTest(platform=platform), TemporaryDirectory() as tmp, \
                    redirect_stdout(StringIO()), redirect_stderr(StringIO()) as err:
                folder = Path(tmp)
                consumers = {**offscreen.CONSUMERS, offscreen.NATIVE_PROBE: adapters('native', windows),
                             PROBE: adapters('external', windows)}
                args = binaries(folder, consumers, windows) + ['--external']
                self.assertEqual(offscreen.main(args), 2)
                self.assertIn('--external requires --native', err.getvalue())
                args.append('--native')
                self.assertEqual(offscreen.main(args), 0)
                for missing in (offscreen.NATIVE_PROBE, PROBE):
                    partial = {k: v for k, v in consumers.items() if k != missing}
                    (folder / 'build.ninja').write_text(graph(windows, partial), encoding='utf-8')
                    self.assertEqual(offscreen.main(args), 2)

    def test_pressure_requires_both_probes_and_its_own_binary(self):
        for windows, platform in PLATFORMS:
            with self.subTest(platform=platform), TemporaryDirectory() as tmp, \
                    redirect_stdout(StringIO()), redirect_stderr(StringIO()) as err:
                folder = Path(tmp)
                native, external = adapters('native', windows), adapters('external', windows)
                consumers = {**offscreen.CONSUMERS, offscreen.NATIVE_PROBE: native, PROBE: external, PRESSURE: external}
                base = binaries(folder, consumers, windows)
                for flags in ([], ['--native'], ['--external']):
                    err.seek(0)
                    err.truncate()
                    self.assertEqual(offscreen.main(base + ['--pressure'] + flags), 2)
                    self.assertIn('--pressure requires --external and --native', err.getvalue())
                legacy = base + ['--native', '--external']
                args = legacy + ['--pressure']
                self.assertEqual(offscreen.main(args), 0)
                ninja = folder / 'build.ninja'
                for missing in (offscreen.NATIVE_PROBE, PROBE, PRESSURE):
                    partial = {k: v for k, v in consumers.items() if k != missing}
                    ninja.write_text(graph(windows, partial), encoding='utf-8')
                    self.assertEqual(offscreen.main(args), 2, missing)
                for wrong in (native, external[:-1], (*external, 'native-vulkan')):
                    ninja.write_text(graph(windows, {**consumers, PRESSURE: wrong}), encoding='utf-8')
                    self.assertEqual(offscreen.main(args), 2, wrong)
                ninja.write_text(graph(windows, consumers), encoding='utf-8')
                (folder / 'bin' / (PRESSURE + ('.exe' if windows else ''))).unlink()
                self.assertEqual(offscreen.main(legacy), 0)
                self.assertEqual(offscreen.main(args), 2)

    def test_eight_consumers_and_no_embedded_shaders(self):
        self.check_no_embedded_shaders(PROBE, 8)

    def test_nine_consumers_and_no_embedded_pressure_shaders(self):
        self.check_no_embedded_shaders(PRESSURE, 9)

    def check_no_embedded_shaders(self, probe, count):
        for windows, platform in PLATFORMS:
            with self.subTest(platform=platform), TemporaryDirectory() as tmp, redirect_stdout(StringIO()) as out:
                folder = Path(tmp)
                consumers = {**offscreen.WITH_GRAPH, offscreen.NATIVE_PROBE: adapters('native', windows),
                             PROBE: adapters('external', windows)}
                if probe == PRESSURE:
                    consumers[PRESSURE] = consumers[PROBE]
                args = binaries(folder, consumers, windows)
                mesh = offscreen.mesh_payloads(Path(args[-1]))
                compute = [bytes([i]) * 48 for i in range(8, 14)]
                program = [bytes([i]) * 48 for i in range(20, 24)]
                (folder / 'count.cgcompute').write_bytes(encode(compute, 64))
                (folder / 'copy.cggraph').write_bytes(encode(program, magic=b'CGGM'))
                args.extend(['--native', '--external', '--compute', str(folder / 'count.cgcompute'),
                             '--graph', str(folder / 'copy.cggraph')])
                if probe == PRESSURE:
                    args.append('--pressure')
                self.assertEqual(offscreen.main(args), 0)
                checked = [line.split()[0] for line in out.getvalue().splitlines() if line.startswith('bin/')]
                self.assertEqual(len(checked), count)
                self.assertCountEqual(checked, ['bin/' + key + ('.exe' if windows else '') for key in consumers])
                exe = folder / 'bin' / (probe + ('.exe' if windows else ''))
                clean = exe.read_bytes()
                for stage in (*scene.payloads().values(), *scene.payloads('filter').values(),
                              *mesh.values(), *compute, *program):
                    exe.write_bytes(clean + stage)
                    self.assertEqual(offscreen.main(args), 1)

    def test_external_exact_link_inputs(self):
        for windows, platform in PLATFORMS:
            expected = adapters('external', windows)
            consumers = {PROBE: expected}
            good = graph(windows, consumers)
            counts, = scene.inventory(good, platform, consumers).values()
            self.assertEqual({package for package, count in counts.items() if count}, set(expected))
            for owner in expected:
                obj = next(word for word in good.split() if word.startswith(f'obj/cgpui_{owner}/'))
                for bad in ('', obj + ' ' + obj.replace('/a1/', '/a2/'), obj.replace(owner, 'renderer')):
                    with self.subTest(platform=platform, bad=bad), self.assertRaises(ValueError):
                        scene.inventory(good.replace(obj, bad), platform, consumers)
            for other in scene.PACKAGES.keys() - set(expected):
                bad = graph(windows, {PROBE: (*expected, other)})
                with self.subTest(platform=platform, leak=other), self.assertRaises(ValueError):
                    scene.inventory(bad, platform, consumers)

    def test_external_adapters_never_enter_other_consumers(self):
        # Check the old inventories without --external, including misattributed sources.
        for windows, platform in PLATFORMS:
            suffix = '.obj' if windows else '.o'
            existing = {**scene.CONSUMERS, **offscreen.WITH_GRAPH,
                        offscreen.NATIVE_PROBE: adapters('native', windows)}
            for name, packages in existing.items():
                consumers = {name: packages}
                good = graph(windows, consumers)
                for backend in ('vulkan', 'dx12'):
                    source = f'__ws/src/renderer/external_{backend}/external_{backend}{suffix}'
                    for owner in ('external-' + backend, 'renderer'):
                        obj = f'obj/cgpui_{owner}/a1/{source}'
                        bad = good.replace('main' + suffix, 'main' + suffix + ' ' + obj)
                        with self.subTest(platform=platform, name=name, obj=obj), self.assertRaises(ValueError):
                            scene.inventory(bad, platform, consumers)


if __name__ == '__main__':
    unittest.main()
