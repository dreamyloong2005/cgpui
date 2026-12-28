"""Exercise the optional package boundary without compiling platform binaries."""
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import check_scene_consumers as scene


def graph(windows, consumers=scene.CONSUMERS):
    suffix = '.obj' if windows else '.o'
    command = ('$ld /nologo /OUT:$out @$out.rsp $ldflags $unit_ldflags' if windows else
               '$cxx @$out.rsp -o $out $ldflags $unit_ldflags -Wl,--dependency-file=$out.d')
    lines = ['rule cxx_link', f'  command = {command}', '  rspfile = $out.rsp',
             '  rspfile_content = $in_newline']
    for name, packages in consumers.items():
        entry = f'obj/cgpui_{name.split("/")[0]}/a1/main{suffix}'
        inputs = [entry]
        for package in packages:
            for source in (scene.ROOT / scene.PACKAGES[package]).glob('*.cpp'):
                obj = source.relative_to(scene.ROOT).with_suffix(suffix).as_posix()
                inputs.append(f'obj/cgpui_{package}/a1/__ws/{obj}')
        if windows:
            inputs += ['||', 'bin/runtime.dll']
        lines.append('build bin/' + name + ('.exe' if windows else '') + ' : cxx_link ' + ' '.join(inputs))
    return '\n'.join(lines)


class SceneConsumersTest(unittest.TestCase):
    def test_both_link_formats(self):
        for windows in (True, False):
            found = scene.inventory(graph(windows), 'windows' if windows else 'linux')
            self.assertEqual(len(found), 5)
            for name, counts in found.items():
                self.assertEqual(bool(counts['scene-gltf']), 'scene_model' in name)
                self.assertEqual(bool(counts['scene-pass']), 'example-scene' in name)
                self.assertEqual(bool(counts['scene3d']), 'example-scene' in name)

    def test_missing_duplicate_or_misdirected_edges(self):
        good = graph(False)
        for bad in (good.rsplit('\n', 1)[0], good + '\n' + good.splitlines()[-1],
                    good.replace('cxx_link ', 'unknown ', 1), 'subninja elsewhere\n' + good,
                    good.replace('$in_newline', 'fixed'), good.replace('main.o', 'main.obj')):
            with self.assertRaises(ValueError):
                scene.inventory(bad, 'linux')

    def test_missing_duplicate_or_leaked_objects(self):
        good = graph(False)
        model = 'obj/cgpui_scene-gltf/a1/__ws/src/scene_gltf/transform.o'
        self.assertIn(model, good)
        for extra in (model, 'obj/cgpui_tests-scene3d/a1/image_audit.o',
                      'obj/cgpui_ui/a1/__ws/tests/scene3d/pressure.o',
                      'obj/cgpui_ui/a1/__ws/src/scene_gltf/nodes.o'):
            with self.assertRaises(ValueError):
                scene.inventory(good.replace('main.o', 'main.o ' + extra, 1), 'linux')
        for replacement in ('', model + ' ' + model, model + ' ' + model.replace('a1/', 'b2/')):
            with self.assertRaises(ValueError):
                scene.inventory(good.replace(model, replacement), 'linux')

    def test_check_executables_too(self):
        with TemporaryDirectory() as temp, redirect_stdout(StringIO()):
            directory = Path(temp)
            (directory / 'build.ninja').write_text(graph(False), encoding='utf-8')
            data = b'\x7fELF\x02\x01' + bytes(100)
            payload = b''.join(v for k, v in scene.payloads().items() if k.endswith('_spirv'))
            for name, packages in scene.CONSUMERS.items():
                path = directory / 'bin' / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data + (payload if packages else b''))
            args = ['--platform', 'linux', temp]
            self.assertEqual(scene.main(args), 0)
            plain = directory / 'bin/component-lab/lab_empty'
            plain.write_bytes(data + payload)
            self.assertEqual(scene.main(args), 1)
            plain.write_bytes(data)
            model = directory / 'bin/example-scene-gltf/lab_scene_model'
            model.write_bytes(data + payload * 2)
            self.assertEqual(scene.main(args), 1)


if __name__ == '__main__':
    unittest.main()
