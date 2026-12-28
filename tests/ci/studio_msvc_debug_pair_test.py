"""CodeView must vary only the symbols, never the chosen sources or link inputs."""
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import studio_msvc_debug_pair as pair
from size_tools.studio_msvc_files import digest, save, write
from size_tools.studio_msvc_source import LINES, MEMBERS, PROFILES
from size_tools.svg_targets import targets


class PairTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.original = self.root / 'ordinary'
        self.debug = self.root / 'debug'
        self.database = self.debug / LINES / 'commands.json'
        self.directory = self.debug / 'source/target/x86_64-windows-msvc/0123456789abcdef'
        self.graph = self.directory / 'build.ninja'
        write(self.graph, b'graph')
        save(self.database, [])
        self.records = {'object': 'digest'}
        names = targets(True)[1]
        self.names = {name: 'order' for name in names}
        self.images = {name: dict(exe_sha256=name) for name in names}
        self.runs = {}
        for profile in (*PROFILES, LINES):
            line = profile == LINES
            row = dict.fromkeys(pair.compare.SAME, 'same')
            build = dict(mcpp='version', profile=profile, jobs=1, cache='local', ninja_log_sha256='log',
                         triple='x86_64-pc-windows-msvc', configure_only=False,
                         commands_sha256=digest(self.database) if line else 'cmd-' + profile,
                         graph_sha256=digest(self.graph) if line else 'graph-' + profile,
                         directory=self.directory.name if line else profile,
                         source_sha256=sha256(b'codeview' if line else b'original').hexdigest())
            row.update(build=build, links_sha256=self.names.copy(), objects_sha256=pair.fingerprint(self.records),
                       compiler_switches=['/O2', '/MT', '/DNDEBUG'] + (['/Z7'] if line else []),
                       object_kinds={'coff': 12}, linker_switches=[])
            self.runs[profile] = row
        self.report = self.original / 'profiles.json'
        self.verified = self.debug / LINES / 'verified.json'
        self.profiles_pin = save(self.report, dict(schema='cgpui.studio.msvc-profiles.v1', members=MEMBERS,
                                 configure_only=False, release_accepted=False, package=pair.compare.PACKAGE,
                                 runs={k: self.runs[k] for k in PROFILES},
                                 programs={n: dict(release=v) for n, v in self.images.items()}))
        self.pin = save(self.verified, self.runs[LINES])
        self.enterContext(patch.object(pair, 'inventory', return_value=({}, b'', b'codeview')))
        self.inspect = self.enterContext(patch.object(pair, 'inspect', side_effect=self.check))
        self.enterContext(patch.object(pair.compare, 'stage', return_value=self.images))
        self.enterContext(patch.object(pair, 'probe_edges', return_value={}))
        self.order = self.enterContext(patch.object(pair, 'ordered_links', return_value=self.names))
        self.enterContext(patch.object(pair, 'inspect_inputs', return_value=self.records))

    def check(self, folder, identity, profile, build, linker, *, configure):
        self.assertFalse(configure)
        self.assertEqual(identity, build['source_sha256'])
        return self.runs[profile]

    def match(self):
        return pair.match(self.original, self.debug, self.profiles_pin, self.pin, 'link')

    def test_complete_pair_rechecked_before_and_after_replay(self):
        result = self.match()
        self.assertEqual(result.directory, self.directory)
        self.assertEqual(result.records, self.records)
        pair.unchanged(result, self.original, self.debug, self.profiles_pin, self.pin, 'link')
        self.assertEqual(self.inspect.call_count, 4)
        self.verified.write_bytes(b'changed')
        with self.assertRaisesRegex(ValueError, 'reports changed'):
            pair.unchanged(result, self.original, self.debug, self.profiles_pin, self.pin, 'link')

    def test_mismatched_or_missing_inputs_even_when_the_report_itself_is_pinned(self):
        original = self.runs[LINES]
        for key in (*pair.compare.SAME, 'object_kinds', 'linker_switches', 'compiler_switches',
                    'source_sha256', 'mcpp', 'triple', 'ninja_log_sha256'):
            row = self.runs[LINES] = deepcopy(original)
            if key == 'ninja_log_sha256':
                del row['build'][key]
            else:
                (row if key in row else row['build'])[key] = ['wrong']
            record = self.debug / LINES / (key + '.json')
            self.pin = save(record, row)
            self.verified.write_bytes(record.read_bytes())
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.match()

    def test_reinspected_row_must_equal_saved_evidence(self):
        self.runs['release']['objects_sha256'] = 'new'
        with self.assertRaisesRegex(ValueError, 'Changed release'):
            self.match()

    def test_reconstructed_inputs_must_match_the_pinned_graph_and_objects(self):
        for path in (self.database, self.graph, self.report, self.verified):
            raw = path.read_bytes()
            path.write_bytes(b'changed')
            with self.subTest(path=path), self.assertRaises(ValueError):
                self.match()
            path.write_bytes(raw)
        self.order.return_value = {}
        with self.assertRaisesRegex(ValueError, 'objects or links'):
            self.match()
        self.order.return_value = self.names
        self.records['object'] = 'new'
        with self.assertRaisesRegex(ValueError, 'objects or links'):
            self.match()


if __name__ == '__main__':
    unittest.main()
