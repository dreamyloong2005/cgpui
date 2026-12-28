"""Exercise the Windows object inventory offline, without invoking the compiler."""
from hashlib import sha256
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import studio_msvc_inputs as inputs
from size_tools.studio_links import Link

CPP = 'obj/cgpui_ui/132acafe/__ws/src/ui/widget.obj'
C = 'obj/vendor_plutovg/decaf123/source/path.obj'


class InputTests(unittest.TestCase):
    def setUp(self):
        base = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.root = base / 'source'
        self.enterContext(patch.object(inputs, 'ROOT', self.root))
        self.linker, self.compiler = base / 'link.exe', base / 'cl.exe'
        self.target = self.root / 'target/x86_64-windows-msvc/fingerprint'
        self.edges = dict(app=Link([CPP, C], [], {}), probe=Link([C], [], {}))
        self.source = self.root / 'src/ui/widget.cpp'
        self.vendor = self.root / 'third_party/plutovg/source/path.c'
        for file in (self.source, self.vendor, self.linker, self.compiler, self.target / C, self.target / CPP):
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_bytes(file.name.encode())
        (self.root / 'packages/ui').mkdir(parents=True)
        local = self.root / 'packages/ui/../../src/ui/widget.cpp'
        self.database = [self.row(local, CPP), self.row(self.vendor, C)]

    def row(self, source, name):
        obj = str(self.target / name)
        flags = ['/MT', '/O2', '/DNDEBUG', '-I' + str(source.parent)]
        if source.suffix == '.cpp':
            flags += ['/std:c++latest', '/ifcSearchDir', str(self.target / 'ifc.cache')]
        return dict(directory=str(self.target), file=str(source), output=obj,
                    arguments=[str(self.compiler), *flags, '-c', str(source), '-o', obj])

    def inspect(self):
        return inputs.inspect_inputs(self.target, self.edges, self.database, self.linker)

    def test_shared_objects_hashed_once_in_link_order(self):
        other = self.row(self.root / 'unused.c', 'obj/unused/file.obj')
        self.database = [other, *reversed(self.database), other]
        result = self.inspect()
        self.assertEqual(list(result), [CPP, C])
        for name, data, language in ((C, b'path.obj', 'c'), (CPP, b'widget.obj', 'c++')):
            self.assertEqual(result[name], dict(language=language, bytes=len(data), sha256=sha256(data).hexdigest()))
        (self.target / C).write_bytes(b'new-data')
        self.assertNotEqual(result[C]['sha256'], self.inspect()[C]['sha256'])

    def test_only_configured_sdk_include_outside_workspace(self):
        sdk = self.root.parent / 'VulkanSDK'
        (sdk / 'Include').mkdir(parents=True)
        self.database[0]['arguments'].insert(1, '-I' + str(sdk / 'Include'))
        with patch.dict(os.environ, VULKAN_SDK=str(sdk)):
            self.assertNotIn(str(sdk), str(self.inspect()))
            self.database[0]['arguments'][1] = '-I' + str(sdk)
            with self.assertRaises(ValueError):
                self.inspect()

    def test_compile_options_and_tail(self):
        args = self.database[0]['arguments']
        for bad in ('/GL', '/Z7', '/Zi', '/ZI', '/Gy-', '/Gw', '/Od', '/MD', '/O2', '-UNDEBUG',
                    '/D_DEBUG', '@args.rsp', '/Foelsewhere.obj', '/link'):
            with self.subTest(flag=bad), self.assertRaises(ValueError):
                self.database[0]['arguments'] = [*args[:1], bad, *args[1:]]
                self.inspect()
        for i in (0, 1, 2, 3, -5, -4, -3, -2, -1):
            with self.subTest(index=i), self.assertRaises(ValueError):
                self.database[0]['arguments'] = args.copy()
                self.database[0]['arguments'][i] = '/nologo'
                self.inspect()

    def test_ambiguous_and_missing_database_entries(self):
        first, second = self.database
        source_alias = self.row(self.source, 'obj/other/widget.obj')
        output_alias = self.row(self.root / 'unused.cpp', CPP.upper())
        for rows in ([first], [second, first, first], [first, second, source_alias], [first, second, output_alias],
                     [dict(first, directory=str(self.root)), second], [first, dict(second, arguments=None)]):
            with self.subTest(rows=len(rows)), self.assertRaises(ValueError):
                self.database = rows
                self.inspect()

    def test_source_identity_and_workspace(self):
        for path in (self.root.parent / 'widget.cpp', self.root / 'widget.cpp', self.root / 'other.cpp'):
            path.write_bytes(b'text')
            with self.subTest(path=path.name), self.assertRaises(ValueError):
                self.database[0] = self.row(path, CPP)
                self.inspect()

    def test_member_relative_source_and_wrong_sibling_compiler(self):
        path = self.root / 'path.c'
        path.write_bytes(b'text')
        self.database[1] = self.row(path, C)
        with self.assertRaises(ValueError):
            self.inspect()
        self.database[1] = self.row(self.vendor, C)
        other = self.root / 'cl.exe'
        other.write_bytes(b'compiler')
        self.database[1]['arguments'][0] = str(other)
        with self.assertRaises(ValueError):
            self.inspect()

    def test_main_cannot_be_swapped_between_example_members(self):
        rows = []
        for member in ('media', 'data_grid'):
            source = self.root / 'examples' / member / 'main.cpp'
            source.parent.mkdir(parents=True)
            source.write_bytes(member.encode())
            name = 'obj/cgpui_example-' + member.replace('_', '-') + '/deadbeef/main.obj'
            self.edges['app'].objects.append(name)
            (self.target / name).parent.mkdir(parents=True)
            (self.target / name).write_bytes(b'main')
            rows.append((source, name))
        self.database.extend(self.row(*row) for row in rows)
        self.assertEqual(len(self.inspect()), 4)
        self.database[2:] = [self.row(rows[1 - i][0], rows[i][1]) for i in range(2)]
        with self.assertRaisesRegex(ValueError, 'mismatched MSVC source'):
            self.inspect()

    def test_empty_files_and_missing_objects(self):
        for file in (self.source, self.linker, self.compiler, self.target / CPP):
            data = file.read_bytes()
            file.write_bytes(b'')
            with self.subTest(file=file.name), self.assertRaises(ValueError):
                self.inspect()
            file.write_bytes(data)
        (self.target / C).unlink()
        with self.assertRaises(ValueError):
            self.inspect()

    def test_redirected_object(self):
        (self.target / C).unlink()
        try:
            (self.target / C).symlink_to(self.target / CPP)
        except OSError:
            self.skipTest('Requires permission to create symlinks')
        with self.assertRaises(ValueError):
            self.inspect()

    def test_invalid_edges(self):
        for names in ([], [CPP, CPP], [CPP, CPP.upper()], [CPP.replace('src/', 'src/../src/')],
                      [str(self.target / CPP)], [CPP.replace('/', '\\')]):
            with self.subTest(names=names), self.assertRaises(ValueError):
                self.edges['app'].objects = names
                self.inspect()


if __name__ == '__main__':
    unittest.main()
