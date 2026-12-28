"""Five baseline programs, one uncounted probe, no real compiler or linker."""
from hashlib import sha256
import json
import os
from pathlib import Path
from subprocess import CompletedProcess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from studio_image_codec_inputs import LEAF, codec_inputs
from studio_links_test import BASE, libraries
from studio_msvc_objects_test import coff
from studio_pe_test import OPTIONAL, change, image

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import lab_links
from size_tools.consumers import CONSUMERS, PROBE


class LabLinksTest(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(os.environ, CL='', _CL_='', LINK='', _LINK_='', LIB='fixture'))
        self.compiler = self.root / 'tool chain' / 'cl.exe'
        self.compiler.parent.mkdir()
        self.linker = self.compiler.with_name('link.exe')
        self.linker.touch()
        self.enterContext(patch('shutil.which', return_value=str(self.compiler.with_name('dumpbin.exe'))))
        self.maps = self.root / 'map evidence'
        self.run = self.enterContext(patch('subprocess.run', side_effect=self.fake_link))
        graph = [f'{key} = "{path.as_posix()}"' for key, path in
                 [('cc', self.compiler), ('cxx', self.compiler), ('ld', self.linker)]]
        graph += ['cflags = /nologo /MT /O2 /DNDEBUG', 'cxxflags = /MT /O2 /DNDEBUG',
                  'ldflags = ' + libraries(BASE + ['user32']), 'rule cxx_link',
                  '  command = $ld /nologo /OUT:$out @$out.rsp $ldflags $unit_ldflags',
                  '  rspfile = $out.rsp', '  rspfile_content = $in_newline']
        self.rows, self.files = {}, {}
        for name in (*CONSUMERS, PROBE):
            pkg = {'hello_window': 'hello-window', 'example_workbench': 'example-workbench'}.get(name, 'component-lab')
            path = self.root / 'bin' / pkg / (name + '.exe')
            path.parent.mkdir(exist_ok=True, parents=True)
            path.write_bytes(image(1))
            self.files[name] = path
            if name == PROBE:
                continue
            self.rows[name] = dict(exe_sha256=sha256(image(1)).hexdigest(), exe_bytes=len(image(1)),
                                   pe=dict(direct_imports=['kernel32.dll']))
            owners = ('core platform platform-win32 renderer renderer-dx12 renderer-vulkan renderer-windows '
                      'renderer-win32-composition ui').split() + [pkg] + ([] if name == 'hello_window' else ['app'])
            inputs = [f'obj/cgpui_{o}/abcd1234/{o}.obj' for o in owners]
            entry = {'lab_button': 'button', 'lab_empty': 'empty'}.get(name, 'main')
            inputs[owners.index(pkg)] = f'obj/cgpui_{pkg}/abcd1234/{entry}.obj'
            inputs.extend(codec_inputs('obj'))
            inputs += ['obj/vendor_lunasvg/abcd1234/luna.obj', 'obj/vendor_plutovg/abcd1234/pluto.obj']
            for obj in inputs:
                (self.root / obj).parent.mkdir(exist_ok=True, parents=True)
                (self.root / obj).write_bytes(coff())
            graph.append(f'build bin/{pkg}/{name}.exe : cxx_link ' + ' '.join(inputs))
        self.graph = self.root / 'build.ninja'
        self.data = '\n'.join(graph) + '\n'
        self.graph.write_bytes(self.data.encode())

    def fake_link(self, command, cwd, stdout, timeout):
        self.assertEqual(cwd, self.root)
        self.assertEqual(command[:2], [self.linker, '/nologo'])
        self.assertEqual(command[3], '/MAP')
        self.assertEqual(command.count('user32.lib'), 2)
        objects = Path(command[4][1:]).read_text('utf-8-sig').splitlines()
        self.assertEqual(objects[0], 'obj/cgpui_core/abcd1234/core.obj')
        exe = Path(command[2].removeprefix('/OUT:'))
        exe.write_bytes(image(2))
        exe.with_suffix('.map').write_bytes(b' Address Publics by Value Rva+Base Lib:Object\n'
                                          b' 0001:00000010 test 0000000140001010 f core.obj\n Static symbols\n')
        return CompletedProcess(command, 0, b'')

    def inspect(self, destination=None):
        return lab_links.inspect(self.files, self.rows, str(self.compiler), destination)

    def test_inventory_without_relink(self):
        result = self.inspect()
        self.run.assert_not_called()
        self.assertEqual(result['maps'], {})
        self.assertEqual(result['graph_sha256'], sha256(self.graph.read_bytes()).hexdigest())
        self.assertEqual(set(result['owners']), set(CONSUMERS))
        self.assertNotIn('cgpui_app', result['owners']['hello_window'])
        self.assertEqual(result['owners']['example_workbench']['cgpui_app'], 1)
        self.assertEqual(result['libraries']['lab_empty'], sorted(libraries(BASE).split()))
        json.dumps(result)

    def test_five_verified_maps_only(self):
        result = self.inspect(self.maps)
        self.assertEqual(self.run.call_count, 5)
        self.assertEqual({path.stem for path in self.maps.iterdir()}, set(CONSUMERS))
        for name in CONSUMERS:
            record = result['maps'][name]
            self.assertEqual(record['normalized_pe_sha256'], sha256(image(0)).hexdigest())
            self.assertEqual(record['map_sha256'], sha256((self.maps / (name + '.map')).read_bytes()).hexdigest())
        self.assertFalse(list(self.root.rglob('*.rsp')))

    def test_codec_leaf_required_on_every_consumer_when_extracted(self):
        old, leaf = codec_inputs('obj'), codec_inputs('obj', LEAF)
        for obj in leaf:
            (self.root / obj).parent.mkdir(exist_ok=True, parents=True)
            (self.root / obj).write_bytes(coff())
        self.graph.write_bytes(self.data.replace(' '.join(old), ' '.join(leaf), 1).encode())
        with self.assertRaisesRegex(ValueError, 'codec'):
            self.inspect()
        self.graph.write_bytes(self.data.replace(' '.join(old), ' '.join(leaf)).encode())
        self.assertEqual([row[LEAF] for row in self.inspect()['owners'].values()], [2] * len(CONSUMERS))
        self.run.assert_not_called()

    def test_graph_replaced_during_replay_leaves_no_maps(self):
        def replace_graph(*args, **kwargs):
            self.graph.write_bytes(b'# different build\n')
            return self.fake_link(*args, **kwargs)
        self.run.side_effect = replace_graph
        with self.assertRaisesRegex(ValueError, 'graph changed'):
            self.inspect(self.maps)
        self.assertFalse(self.maps.exists() or list(self.root.rglob('*.rsp')))

    def test_reject_embedded_certificate(self):
        signed = change(image(1), OPTIONAL + 112 + 4 * 8, 1536)
        self.files['lab_empty'].write_bytes(signed)
        self.rows['lab_empty']['exe_sha256'] = sha256(signed).hexdigest()
        with self.assertRaisesRegex(ValueError, 'certificate'):
            self.inspect(self.maps)
        self.run.assert_not_called()

    def test_reject_graph_or_input_drift_before_relink(self):
        for before, after in [('hello_window.exe : cxx_link', 'hello_window.exe : cxx_link obj/cgpui_app/a.obj'),
                              ('cgpui_ui/', 'cgpui_devtools/'), (' /MT ', ' /MD '), (' /O2 ', ' /Od '),
                              ('/DNDEBUG', '/DNDEBUG /GL'), ('gdi32.lib', 'mfplat.lib'), ('cl.exe', 'other.exe'),
                              ('lab_button.exe', 'old.exe'), ('/nologo /OUT:', '/debug /OUT:'),
                              ('/button.obj', '/empty.obj'), ('/main.obj', '/effect.obj'),
                              ('obj/vendor_plutovg', 'obj/../vendor_plutovg')]:
            self.graph.write_bytes(self.data.replace(before, after).encode())
            with self.subTest(after=after), self.assertRaises(ValueError):
                self.inspect(self.maps)
        self.graph.write_bytes(self.data.encode())
        self.rows['component_lab']['pe']['direct_imports'] = ['PDFium.dll']
        with self.assertRaisesRegex(ValueError, 'imports'):
            self.inspect(self.maps)
        self.rows['component_lab']['pe']['direct_imports'] = ['kernel32.dll']
        self.files['hello_window'].write_bytes(image(2))
        with self.assertRaises(ValueError):
            self.inspect(self.maps)
        self.run.assert_not_called()

    def test_reject_foreign_object_and_mismatched_linker(self):
        with patch('shutil.which', return_value=None), self.assertRaises(ValueError):
            self.inspect(self.maps)
        (self.root / 'obj/cgpui_core/abcd1234/core.obj').write_bytes(coff(machine=0x014c))
        with self.assertRaises(ValueError):
            self.inspect()
        self.run.assert_not_called()


if __name__ == '__main__':
    unittest.main()
