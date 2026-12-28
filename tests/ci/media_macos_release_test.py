"""Synthetic Darwin objects, commands, history and executables; not an Apple build."""
from copy import deepcopy
from hashlib import sha256
import json
import os
from pathlib import Path
import platform
from struct import pack
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
import media_macos_release as gate
from size_tools.build import ROOT
from media_darwin_edges_test import RULE, TOOLS
from media_macho_fixture_test import CONTROLS, EXTRA, FRAMEWORKS, MEDIA, OUTPUT, STUDIO, macho

OBJECT = pack('<14I', 0xfeedfacf, 0x0100000c, 0, 1, 1, 24, 0, 0, 0x32, 24, 1, 0, 0, 0)


class ReleaseInputs(unittest.TestCase):
    def setUp(self):
        self.target = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.root = self.target / 'release'
        self.db = {}
        self.inputs = {}
        artifacts = []
        for key in (*CONTROLS, STUDIO, MEDIA):
            package, name = key.split('/')
            path = self.root / 'bin' / key
            path.parent.mkdir(parents=True)
            audio = OUTPUT + EXTRA if key == MEDIA else OUTPUT if key == STUDIO else ()
            path.write_bytes(macho(audio, FRAMEWORKS if audio else ()))
            artifacts.append(dict(name=name, kind='bin', path=str(path)))
            entry = gate.ENTRIES[key]
            obj = f'obj/cgpui_{package}/012abcde/{Path(entry).stem}.o'
            self.inputs[key] = [self.add(obj, entry)]
            if key in CONTROLS:
                continue
            folders = ['', 'player', 'avi', 'mjpeg', 'coreaudio']
            if key == MEDIA:
                folders.extend(['coreaudio_devices', 'audiofile'])
            for subdir in folders:
                owner = 'cgpui_media' + ('-' + subdir.replace('_', '-') if subdir else '')
                for src in sorted((ROOT / 'src/media' / subdir).iterdir()):
                    if src.suffix in ('.mm', '.cpp'):
                        file = src.relative_to(ROOT).as_posix()
                        obj = f'obj/{owner}/1234abcd/__ws/{Path(file).with_suffix(".o").as_posix()}'
                        self.inputs[key].append(self.add(obj, file))
        self.data = dict(status='ok', artifacts=artifacts, configuration=dict(
            triple='arm64-apple-darwin26.0', fingerprint='fixture', outputDir=str(self.root), profile='release'))
        self.watch = next(obj for obj in self.inputs[MEDIA] if obj.endswith('/watch.o'))

    def add(self, obj, file):
        src = str(ROOT / file)
        path = self.root / obj
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(OBJECT)
        self.db[obj] = dict(directory=str(self.root), file=src, output=obj,
                            arguments=['clang++', '-DPRIVATE_FIXTURE', '-c', src, '-o', obj])
        return obj

    def audit(self, skip='', extra=()):
        edges = ''.join(f'build bin/{key} : cxx_link {" ".join(row)}' + '\n' for key, row in self.inputs.items())
        (self.root / 'build.ninja').write_text(TOOLS + RULE + edges, encoding='utf8')
        outputs = [*self.db, *('bin/' + key for key in self.inputs)]
        log = '# ninja log v7\n' + ''.join(f'0\t1\t2\t{p}\tf00d\n' for p in outputs if p != skip)
        (self.root / '.ninja_log').write_text(log, encoding='utf8')
        raw = json.dumps([*self.db.values(), *extra]).encode()
        return gate.inspect_build('fixture', self.data, raw, self.target)

    def test_complete_four_consumer_report(self):
        report = self.audit()
        self.assertNotIn('PRIVATE_FIXTURE', json.dumps(report))
        self.assertNotIn(self.target.name, json.dumps(report))
        self.assertEqual(report['links']['objects'][self.watch]['sha256'], sha256(OBJECT).hexdigest())
        for name, row in report['programs'].items():
            self.assertEqual(report['links']['edges']['bin/' + name], self.inputs[name])
            counts = row['media_objects']
            self.assertEqual(counts.get('cgpui_media-coreaudio', 0), 0 if name in CONTROLS else 5)
            self.assertEqual(counts.get('cgpui_media-coreaudio-devices', 0), 2 if name == MEDIA else 0)
            self.assertEqual(counts.get('cgpui_media-audiofile', 0), 2 if name == MEDIA else 0)
            self.assertEqual(counts.get('cgpui_media-mjpeg', 0), 0 if name in CONTROLS else 3)

    def test_missing_and_leaked_inputs(self):
        for name in (STUDIO, *CONTROLS):
            with patch.dict(self.inputs, {name: self.inputs[name] + [self.watch]}), self.assertRaises(ValueError):
                self.audit()
        for obj in (self.watch, self.inputs[MEDIA][0]):
            with patch.dict(self.inputs, {MEDIA: [p for p in self.inputs[MEDIA] if p != obj]}), self.assertRaises(ValueError):
                self.audit()
        fake = self.add('obj/cgpui_ui/1234abcd/other.o', 'src/media/coreaudio_devices/watch.mm')
        with patch.dict(self.inputs, {MEDIA: [fake if p == self.watch else p for p in self.inputs[MEDIA]]}):
            with self.assertRaises(ValueError):
                self.audit()
        # Correct owner and conventional path alone cannot establish a source.
        self.add(self.watch, 'src/media/coreaudio/output.cpp')
        with self.assertRaises(ValueError):
            self.audit()

    def test_absolute_database_paths_and_unrelated_rows(self):
        before = self.audit()
        row = self.db[self.watch]
        absolute = str(self.root / self.watch)
        row['output'] = row['arguments'][-1] = absolute
        unrelated = dict(row, output='obj/unselected.o')
        report = self.audit(extra=[unrelated])
        self.assertEqual(report['programs'], before['programs'])
        self.assertEqual(report['links']['objects'], before['links']['objects'])
        self.assertNotEqual(report['links']['database_sha256'], before['links']['database_sha256'])

    def test_wrong_build_or_evidence(self):
        for field, value in [('triple', 'arm64-apple-ios'), ('profile', 'dev')]:
            with patch.dict(self.data['configuration'], {field: value}), self.assertRaises(ValueError):
                self.audit()
        for absent in (self.watch, 'bin/' + STUDIO):
            with self.assertRaises(ValueError):
                self.audit(skip=absent)
        row = self.db[self.watch]
        with self.assertRaises(ValueError):
            self.audit(extra=[row])
        for field in ('directory', 'file', 'arguments'):
            corrupt = deepcopy(row)
            corrupt[field] = '.' if field != 'arguments' else ['wrong']
            with patch.dict(self.db, {self.watch: corrupt}), self.assertRaises(ValueError):
                self.audit()
        path = self.root / self.watch
        for bad in (macho(), OBJECT[:12], OBJECT[:40] + pack('<I', 2) + OBJECT[44:]):
            path.write_bytes(bad)
            with self.assertRaises(ValueError):
                self.audit()

    def test_only_one_release_and_no_launch_environment_in_output(self):
        def build(argv, *, cwd, check, timeout, stdout, env):
            self.assertEqual(cwd, ROOT)
            self.assertEqual(argv[:7], ['bash', 'scripts/dev/build.sh', '--release', '-j', '2', '--message-format', 'json'])
            self.assertEqual(argv[7::2], ['-p'] * 4)
            self.assertEqual(set(argv[8::2]), {'examples/' + p for p in ('media', 'studio', 'component_lab', 'hello_window')})
            Path(env['MCPP_COMPILE_COMMANDS']).write_bytes(b'[]')
            return subprocess.CompletedProcess(argv, 0, json.dumps(dict(
                kind='mcpp.build', mcpp=dict(version='fixture'), data=self.data)).encode())
        with patch.object(subprocess, 'run', side_effect=build) as run, patch.object(gate, 'inspect_build') as inspect:
            with patch.object(sys, 'platform', 'linux'), self.assertRaises(ValueError):
                gate.release(2)
            with patch.object(sys, 'platform', 'darwin'), patch.object(platform, 'machine', return_value='arm64'):
                with patch.dict(os.environ, MACOSX_DEPLOYMENT_TARGET='26.0'):
                    gate.release(2)
            run.assert_called_once()
            inspect.assert_called_once_with('fixture', self.data, b'[]', ROOT / 'target')


if __name__ == '__main__':
    unittest.main()
