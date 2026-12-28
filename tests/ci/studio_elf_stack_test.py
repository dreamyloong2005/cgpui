"""Only a real ordered stack pointing to the matching checkout qualifies."""
from hashlib import sha256
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools.studio_elf_stack import frames, unpack


class StackTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()
        for module, name in (('studio', 'paint'), ('dock', 'scene'), ('studio', 'main')):
            directory = self.root / 'examples' / module
            directory.mkdir(exist_ok=True, parents=True)
            (directory / 'mcpp.toml').write_text(f'[package]\nname="example-{module}"\nversion="0.1.0"')
            (directory / f'{name}.cpp').write_text('first\nsecond\nthird\n')
        self.output = """Thread 1 "lab_studio" hit Temporary breakpoint 1, lab::studio::Panels::paint ()
#0  lab::studio::Panels::paint () at example-studio@0.1.0/paint.cpp:1
#1  unrelated () at ./src/dock/paint.cpp:30
#3  0x1234 in lab::dock::Scene::paint () at example-dock@0.1.0/scene.cpp:2
#14 0xabcd in main () at example-studio@0.1.0/main.cpp:3
[Inferior 1 (process 91) exited normally]
"""

    def test_mcpp_paths(self):
        result = frames(self.output, self.root)
        self.assertEqual([row['frame'] for row in result], [0, 3, 14])
        self.assertEqual(result[-1]['source'], 'examples/studio/main.cpp')
        self.assertEqual(result[-1]['line'], 3)

    def test_wrong_stack_or_missing_source(self):
        for before, after in [('main.cpp:3', 'main.cpp:4'), ('#3 ', '#0 '),
                              ('0.1.0', '0.2.0'), ('example-dock@', 'elsewhere/example-dock@'),
                              ('main ()', 'other ()'), ('Temporary breakpoint', 'Breakpoint'),
                              ('exited normally', 'exited with code 1'), ('#1 ', 'received signal SIGABRT\n#1 ')]:
            with self.subTest(after=after), self.assertRaises(ValueError):
                frames(self.output.replace(before, after), self.root)

    def test_payload_cannot_be_substituted_or_overwritten(self):
        zip_path = self.root / 'runtime.zip'
        program = self.root / 'lab_studio'
        with ZipFile(zip_path, 'x') as z:
            z.writestr('lab_studio', b'data')
        row = dict(zip_sha256=sha256(zip_path.read_bytes()).hexdigest(),
                   file='lab_studio', bytes=4, sha256=sha256(b'data').hexdigest())
        for key in row:
            with self.subTest(key=key), self.assertRaises(ValueError):
                unpack(zip_path, {**row, key: 'wrong'}, program)
        self.assertEqual(unpack(zip_path, row, program), b'data')
        with self.assertRaises(FileExistsError):
            unpack(zip_path, row, program)
