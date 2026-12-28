"""Optional linker costs must match the original, staged Windows profile images."""
import gzip
from hashlib import sha256
import json
import os
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from studio_msvc_link_test import MAP
from studio_pe_test import image
import studio_msvc_profiles as cli
from size_tools import studio_msvc_costs as costs, studio_msvc_link as link
from size_tools.studio_links import Link
from size_tools.studio_msvc_compare import SAME


class CostTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.names = costs.targets(True)[1]
        self.edge = Link(['obj/demo/abcdef12/b.obj', 'obj/demo/abcdef12/a.obj'],
                         ['a.lib', 'b.lib', 'a.lib'], {})
        self.edges = {n: self.edge for n in self.names}
        self.runs, self.programs = {}, {n: {} for n in self.names}
        for i, profile in enumerate(costs.PROFILES):
            folder = self.root / 'windows' / profile
            folder.mkdir(parents=True)
            (self.root / profile).mkdir()
            target = self.root / 'source/target/x86_64-windows-msvc' / str(i)
            target.mkdir(parents=True)
            graph = target / 'build.ninja'
            graph.write_bytes(profile.encode())
            hashes = {}
            for name in self.names:
                raw = image(i + 1)
                (folder / (name + '.exe')).write_bytes(raw)
                hashes[name] = sha256(raw).hexdigest()
                self.programs[name][profile] = dict(exe_sha256=hashes[name],
                                                    normalized_pe_sha256=sha256(image(0)).hexdigest())
            build = dict(profile=profile, directory=str(i), source_sha256='same', cache='local', jobs=1,
                         triple='x64', mcpp='v', configure_only=False, commands_sha256=profile,
                         graph_sha256=costs.digest(graph), programs=hashes)
            row = self.runs[profile] = dict.fromkeys(SAME, 'same')
            row.update(build=build, links_sha256=costs.ordered_links(self.edges))
        self.report = self.root / 'profiles.json'
        self.stamp = costs.save(self.report, self.programs)
        self.inspect = self.enterContext(patch.object(costs, 'inspect', side_effect=self.inspect_row))
        self.probe = self.enterContext(patch.object(costs, 'probe_edges', return_value=self.edges))
        self.link = self.enterContext(patch.object(link, 'timed_link', side_effect=self.replay))
        self.enterContext(patch('builtins.print'))
        self.enterContext(patch.dict(os.environ, LINK='', _LINK_=''))
        self.relinked = image(42)
        self.mapping = MAP

    def inspect_row(self, root, source, profile, build, linker, *, configure):
        self.assertEqual((source, build, configure), ('same', self.runs[profile]['build'], False))
        return self.runs[profile]

    def replay(self, args, target, log):
        profile = costs.PROFILES[int(target.name)]
        self.assertEqual(args[:2], ['link.exe', '/nologo'])
        self.assertEqual(args[3], '/MAP')
        self.assertEqual(args[5:], self.edge.libraries + (['/LTCG'] if profile == 'ship-lto' else []))
        self.assertEqual(Path(args[4][1:]).read_text('utf-8-sig').splitlines(), self.edge.objects)
        exe = Path(args[2].removeprefix('/OUT:'))
        self.assertNotIn(self.root / 'windows', exe.parents)
        exe.write_bytes(self.relinked)
        exe.with_suffix('.map').write_bytes(self.mapping)
        log.write_bytes(b'')
        return dict(wall_ns=2000, peak_working_set_bytes=200, peak_commit_bytes=150)

    def collect(self):
        costs.collect(self.root, self.runs, 'link.exe', self.programs, self.stamp)

    def test_only_map_and_log_persist_and_originals_match(self):
        self.collect()
        self.assertEqual(self.inspect.call_count, 8)
        self.assertEqual(self.link.call_count, 4 * len(self.names))
        report = json.loads((self.root / 'link-costs.json').read_bytes())
        self.assertFalse(report['release_accepted'])
        self.assertEqual(report['profiles_sha256'], self.stamp)
        for profile, programs in report['profiles'].items():
            self.assertEqual(programs.keys(), self.names.keys())
            for name, record in programs.items():
                self.assertEqual(record['link']['peak_commit_bytes'], 150)
                self.assertEqual(record['map_sha256'], sha256(MAP).hexdigest())
                path = self.root / profile / 'link-costs' / (name + '.map.gz')
                self.assertEqual(gzip.decompress(path.read_bytes()), MAP)
        self.assertEqual(len(list(self.root.rglob('*.exe'))), 4 * len(self.names))
        self.assertFalse(list(self.root.rglob('*.rsp')))

    def test_override_or_changed_order_prevents_link(self):
        with patch.dict(os.environ, LINK='/LTCG'):
            with self.assertRaisesRegex(ValueError, 'overrides'):
                self.collect()
        self.edge.objects.reverse()
        with self.assertRaisesRegex(ValueError, 'ordered inputs'):
            self.collect()
        self.link.assert_not_called()

    def test_rejected_replay_cannot_be_attributed_to_mcpp(self):
        self.relinked = image(1)[:-1] + b'x'
        with self.assertRaisesRegex(ValueError, 'outside linker timestamps'):
            self.collect()
        self.assertFalse((self.root / 'link-costs.json').exists())
        self.assertFalse(list(self.root.rglob('*.map.gz')))

    def test_optional_component_failure_still_detected(self):
        self.mapping = MAP.replace(b'b.obj', b'compact_upload.obj')
        with self.assertRaisesRegex(ValueError, 'optional chart packer'):
            self.collect()
        self.assertFalse((self.root / 'link-costs.json').exists())

    def test_later_build_drift_prevents_report(self):
        self.inspect.side_effect = lambda *a, **kw: ({} if self.inspect.call_count == 5
                                                     else self.inspect_row(*a, **kw))
        with self.assertRaisesRegex(ValueError, 'Changed link inputs'):
            self.collect()
        self.assertFalse((self.root / 'link-costs.json').exists())

    def test_changed_profiles_report_prevents_publication(self):
        self.report.write_bytes(b'changed')
        with self.assertRaisesRegex(ValueError, 'Changed profiles'):
            self.collect()
        self.assertFalse((self.root / 'link-costs.json').exists())

    def test_changed_map_or_log_prevents_publication(self):
        def inspect(*args, **kwargs):
            if self.inspect.call_count == 5:
                diag = self.root / 'release/link-costs'
                (diag / 'lab_dock.map.gz').write_bytes(gzip.compress(b'replaced'))
                (diag / 'lab_media.log').write_bytes(b'warning')
            return self.inspect_row(*args, **kwargs)
        self.inspect.side_effect = inspect
        with self.assertRaisesRegex(ValueError, 'Changed link diagnostics'):
            self.collect()
        self.assertFalse((self.root / 'link-costs.json').exists())

    def test_configure_only_rejects_costs_before_any_build(self):
        with patch.object(cli, 'build') as build, self.assertRaisesRegex(ValueError, 'actual builds'):
            cli.run(self.root / 'trial', configure=True, link_costs=True)
        build.assert_not_called()

    def test_ranges_opt_in_is_bound_to_verified_replays(self):
        with self.assertRaisesRegex(ValueError, '--link-costs'):
            cli.run(self.root / 'trial', text_ranges=True)
        fresh = self.root / 'retry'
        (self.root / 'release/link-costs').mkdir()
        with patch.object(costs, 'describe', return_value={'file_bytes': 512}) as describe:
            costs.collect(self.root, self.runs, 'link.exe', self.programs, self.stamp, text_ranges=True, diagnostics=fresh)
        with self.assertRaises(FileExistsError):
            costs.collect(self.root, self.runs, 'link.exe', self.programs, self.stamp, diagnostics=fresh)
        self.assertEqual(describe.call_count, 4 * len(self.names))
        report = json.loads((fresh / 'link-costs.json').read_bytes())
        self.assertEqual(report['schema'], 'cgpui.studio.msvc-link-costs.v2')
        for i, profile in enumerate(costs.PROFILES):
            for name in self.names:
                describe.assert_any_call(image(i + 1), MAP, self.edge.objects, ltcg=profile == 'ship-lto')
                self.assertEqual(report['profiles'][profile][name]['text_ranges'], {'file_bytes': 512})


if __name__ == '__main__':
    unittest.main()
