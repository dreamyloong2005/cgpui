"""Exercise both mcpp graph formats and cleanup without compiling or launching a child."""
from pathlib import Path
import os
import sys
from tempfile import TemporaryDirectory
import tomllib
import unittest
from unittest.mock import patch

from studio_image_codec_inputs import LEAF, codec_inputs

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
import preview_source_workspace as source
from size_tools.svg_elf_graph import LIBS


def write(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding='utf-8')
    return path


class WorkspaceTests(unittest.TestCase):
    def setUp(self):
        root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.root = root / 'project'
        self.enterContext(patch.object(source, 'ROOT', self.root))
        self.enterContext(patch.dict('os.environ', VULKAN_SDK='/sdk'))
        self.main = write(self.root / 'examples/inspector/preview.cpp', 'original')
        self.base = self.root / 'build/devtools'
        self.sentinel = write(self.base / 'other/keep', 'unrelated')

    def fixture(self, windows):
        host = 'win32' if windows else 'linux'
        self.enterContext(patch.object(sys, 'platform', host))
        directory = self.root / 'target' / source.TARGETS[host] / '0123456789abcdef'
        ext, exe, shell = ('.obj', '.exe', '.ps1') if windows else ('.o', '', '.sh')
        for script in ('build', 'mcpp-env'):
            write(self.root / 'scripts/dev' / (script + shell), script)
        if windows:
            command = '$ld /nologo /OUT:$out @$out.rsp $ldflags $unit_ldflags'
            owners = source.COMMON
            libs = [*sorted(source.expected_libraries('lab_preview')), 'user32.lib']
            flags = ['  ldflags = ' + ' '.join(libs)]
        else:
            command = '$cxx @$out.rsp -o $out $ldflags $unit_ldflags -Wl,--dependency-file=$out.d'
            owners = source.OWNERS - {'cgpui_tests-svg-windows'}
            libs = ['-Wl,--gc-sections', '-L/sdk/lib', *sorted('-l' + name for name in LIBS), '-lm']
            flags = ['  ldflags = --sysroot=/ -Wl,--sysroot=/ -Wl,--dynamic-linker=/lib64/ld-linux-x86-64.so.2 '
                     f'-L/usr/lib64 -Wl,-rpath,/usr/lib64 -specs={directory}/mcpp-clean-link.specs ' + ' '.join(libs),
                     '  unit_ldflags = -static-libstdc++ -Wl,--disable-new-dtags']
        inputs = [f'obj/{owner}/abcd1234/__ws/src/support{ext}' for owner in sorted(owners)]
        inputs.extend(codec_inputs(ext[1:]))
        inputs.extend(['obj/cgpui_devtools/abcd1234/__ws/src/devtools/preview' + ext,
                       'obj/cgpui_component-lab/abcd1234/progress' + ext, 'obj/cgpui_inspector/abcd1234/pipes' + ext])
        for item in inputs:
            write(directory / item, 'object')
        graph = ['rule cxx_link', '  command = ' + command, '  rspfile = $out.rsp', '  rspfile_content = $in_newline']
        for name, entry in [('preview', 'preview'), ('inspector', 'main')]:
            edge = f'build bin/inspector/lab_{name}{exe} : cxx_link obj/cgpui_inspector/abcd1234/{entry}{ext} '
            graph.extend([edge + ' '.join(inputs) + (' || bin/runtime.dll' if windows else ''), *flags])
        write(directory / 'build.ninja', '\n'.join(graph))
        return directory, inputs, libs, shell

    def test_only_the_entry_is_copied_and_only_common_objects_are_reused(self):
        for windows in (True, False):
            directory, inputs, libs, shell = self.fixture(windows)
            with source.source_workspace(str(directory)) as (work, count):
                self.assertEqual(work.parent, self.base)
                self.assertEqual(count, len(inputs))
                self.assertEqual((work / 'scripts/dev' / ('build' + shell)).read_text(), 'build')
                settings = tomllib.loads((work / 'mcpp.toml').read_text())['workspace']
                self.assertEqual(settings['members'], ['examples/inspector'])
                self.assertEqual(settings['build']['cxx_runtime'], 'self-contained')
                app = work / 'examples/inspector'
                package = tomllib.loads((app / 'mcpp.toml').read_text())
                self.assertEqual(package['targets'], {'lab_preview': dict(kind='bin', main='preview.cpp')})
                rsp = work / 'deps.rsp'
                self.assertEqual(package['build']['ldflags'], ['@' + rsp.as_posix(), *libs])
                self.assertEqual(rsp.read_text().splitlines(), [f'"{(directory / obj).as_posix()}"' for obj in inputs])
                self.assertEqual((app / 'preview.cpp').read_text(), 'original')
                write(app / 'preview.cpp', 'temporary')
                self.assertEqual(self.main.read_text(), 'original')
            self.assertFalse(work.exists())
            self.assertEqual(self.sentinel.read_text(), 'unrelated')

    def test_reject_wrong_or_ambiguous_links_and_untrusted_flags(self):
        for windows in (True, False):
            directory, inputs, _, _ = self.fixture(windows)
            graph = directory / 'build.ninja'
            good = graph.read_text()
            edge = good.splitlines()[4]
            ext = '.obj' if windows else '.o'
            item = inputs[-1]
            for stem in ('preview', 'main'):
                write(directory / item.replace('pipes', stem), 'other entry')
            for replacement in ('../escape' + ext, inputs[0], item.replace('pipes', 'main'),
                                item.replace('pipes', 'preview'), item.replace('pipes', 'extra/../pipes'),
                                item.replace('inspector', 'tests-ui'), item + ' ' + item):
                # Even matching edits on both links cannot introduce extra entry points.
                self.reject(graph, good.replace(item, replacement))
            for bad in ('subninja hidden\n' + good, good + '\n' + edge,
                        good.replace('lab_preview', 'other'), good.replace('$in_newline', '$fixed'),
                        good.replace(' : cxx_link ', ' : cc_link ', 1), good.replace(item, '', 1),
                        good.replace('/preview' + ext, '/main' + ext, 1),
                        good.replace('  ldflags = ', '  ldflags = @other.rsp '),
                        good.replace('user32.lib', 'other.lib') if windows else good.replace('/sdk/lib', '/other/lib')):
                self.reject(graph, bad)
            write(directory / item, '')
            self.reject(graph, good)

    def test_codec_leaf_replaces_both_renderer_objects_on_both_links(self):
        for windows in (True, False):
            directory, inputs, _, _ = self.fixture(windows)
            graph = directory / 'build.ninja'
            suffix = 'obj' if windows else 'o'
            old, leaf = codec_inputs(suffix), codec_inputs(suffix, LEAF)
            for obj in leaf:
                write(directory / obj, 'codec')
            raw = graph.read_text().replace(' '.join(old), ' '.join(leaf))
            write(graph, raw)
            with source.source_workspace(directory) as (_, count):
                self.assertEqual(count, len(inputs))
            for replacement in ('', old[0], leaf[1], ' '.join(old)):
                self.reject(graph, raw.replace(leaf[0], replacement))

    def test_linux_system_vulkan_needs_no_sdk_or_foreign_specs(self):
        directory, _, _, _ = self.fixture(False)
        graph = directory / 'build.ninja'
        write(graph, graph.read_text().replace('-L/sdk/lib ', ''))
        del os.environ['VULKAN_SDK']
        with source.source_workspace(directory) as (work, _):
            package = tomllib.loads((work / 'examples/inspector/mcpp.toml').read_text())
            flags = package['build']['ldflags']
            self.assertIn('-lvulkan', flags)
            self.assertIn('-Wl,--gc-sections', flags)
            self.assertFalse(any(f.startswith(('-L', '-specs=')) for f in flags))

    def test_redirected_output_is_not_a_valid_link_input(self):
        directory, inputs, _, _ = self.fixture(True)
        path = directory / inputs[-1]
        try:
            path.with_name('alias.obj').symlink_to(self.sentinel)
        except OSError:
            self.skipTest('Symlink creation unavailable')
        graph = directory / 'build.ninja'
        self.reject(graph, graph.read_text().replace('pipes.obj', 'alias.obj'))

    def reject(self, graph, contents):
        write(graph, contents)
        with self.assertRaises(ValueError), source.source_workspace(graph.parent):
            self.fail('Invalid graph accepted')

    def test_no_fallback_to_another_configuration(self):
        directory, *_ = self.fixture(True)
        for invalid in (directory.name, directory.parent, directory.parent / 'unknown',
                        self.root / 'other' / directory.name, directory / '..' / directory.name):
            with self.assertRaisesRegex(ValueError, 'native mcpp output'), source.source_workspace(invalid):
                self.fail('Wrong directory accepted')

    def test_cleanup_even_when_preparation_or_the_experiment_fails(self):
        directory, *_ = self.fixture(True)
        with self.assertRaisesRegex(RuntimeError, 'candidate failed'):
            with source.source_workspace(directory) as (work, _):
                write(work / 'target/broken', 'rejected')
                raise RuntimeError('candidate failed')
        self.assertFalse(work.exists())
        with patch.object(source.shutil, 'copyfile', side_effect=OSError('copy failed')):
            with self.assertRaises(OSError), source.source_workspace(directory):
                self.fail('Copy failure ignored')
        self.assertEqual(list(self.base.iterdir()), [self.sentinel.parent])
        self.assertEqual(self.main.read_text(), 'original')


if __name__ == '__main__':
    unittest.main()
