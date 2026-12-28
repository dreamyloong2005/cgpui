"""Controlled probe composition and evidence gates; no applications or tools are run."""
from contextlib import nullcontext
import json
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import studio_msvc_crash_frames_test as fixture
import studio_msvc_crash as cli
from size_tools.studio_links import Link
from size_tools.studio_msvc_files import digest, write

MAIN = 'obj/cgpui_example-dock/33333333/main.obj'
DOCK = 'obj/cgpui_dock/11111111/__ws/src/dock/paint.obj'
OTHER = 'obj/cgpui_ui/22222222/__ws/src/ui/paint.obj'
LIBS = ['user32.lib', 'ole32.lib', 'user32.lib']


class CrashTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory(prefix='probe test '))).resolve() / 'trial'
        self.folder = self.root / 'workspace'
        self.report = self.root / 'controlled-exception.json'
        edge = Link([MAIN, OTHER, DOCK, MAIN.replace('main.', 'scene.')], LIBS, {})
        self.build = dict(mcpp='version', profile='ship-lines', jobs=1, cache='local', triple='x64')
        lines = dict(tools_sha256={'cl': 'id'}, build=self.build)
        self.pair = SimpleNamespace(directory=self.root.parent, edges={'lab_dock': edge}, lines=lines)
        ctx = cli.common.Trial(self.pair, self.root, fixture.ROOT, 'link', 'symbolizer', dict(release_accepted=False))
        self.enterContext(patch('builtins.print'))
        self.pre = self.enterContext(patch.object(cli.common, 'verified', return_value=nullcontext(ctx)))
        self.enterContext(patch.object(cli.link, 'build', side_effect=self.compile))
        self.link = self.enterContext(patch.object(cli.link, 'replay_map', side_effect=self.linker))
        self.identify = self.enterContext(patch.object(cli.link, 'verify_pdb', return_value={'age': 1}))
        self.run_probe = self.enterContext(patch.object(cli.probe, 'observe', side_effect=self.observe))
        self.resolve = self.enterContext(patch.object(cli, 'isolated', side_effect=self.resolve_frames))

    def compile(self, root, source, tool):
        self.assertEqual(root, self.folder)
        target = root / 'target/x86_64-windows-msvc/0123456789abcdef'
        for file in (target / cli.link.ARCHIVE, target / '.ninja_log', target / 'build.ninja',
                     root / 'commands.json', root / 'probe/studio_crash_probe.cpp'):
            write(file, fixture.CPP.read_bytes())
        sha = digest(fixture.CPP)
        objects = {}
        for src in cli.link.SOURCES:
            key = f'obj/trial_probe/1234abcd/{Path(src).stem}.obj'
            write(target / key, src.encode())
            objects[key] = dict(sha256=digest(target / key))
        self.paths = tuple(target / k for k in objects)
        return self.paths, dict(self.build, directory=target.name, objects=objects, tools_sha256={'cl': 'id'},
                                files={'probe/studio_crash_probe.cpp': sha}, commands_sha256=sha,
                                graph_sha256=sha, ninja_log_sha256=sha, archive_sha256=sha)

    def linker(self, scratch, directory, inputs, tool, diag, name, options):
        self.assertEqual(inputs.objects, [*(f'"{path}"' for path in self.paths), OTHER, DOCK])
        self.assertEqual(inputs.libraries, LIBS)
        self.pdb = self.root / 'symbols/studio_crash_probe.pdb'
        self.assertEqual(options, [*cli.link.FLAGS['pdb'], '/PDB:' + str(self.pdb)])
        write(self.pdb, b'pdb')
        for ext, data in [('log', b''), ('map', fixture.MAP), ('rsp', b'list'), ('exe', fixture.pe())]:
            write(diag / (name + '.' + ext), data)
        return fixture.pe(), fixture.MAP, dict(wall_ns=10)

    def observe(self, root, sha, *, enabled):
        self.assertTrue(enabled)
        self.assertEqual(sha, digest(self.root / 'bin/studio_crash_probe.exe'))
        write(self.root / 'exception.stdout', b'data')
        return [dict(case='exception', stdout='data')], fixture.RETURN

    def resolve_frames(self, tool, exe, image, pdb, samples, *, options):
        self.assertEqual(options, ('--no-inlines',))
        self.assertEqual(samples, fixture.EXPECTED)
        rows = [[name, site.replace(str(fixture.PROBE), str(self.folder / 'probe'))]
                for name, (_, site) in fixture.output()]
        return dict(sha256=digest(pdb), age=1, missing_rejected=True, public_rvas=samples), rows

    def invoke(self, enabled=True):
        return cli.run('a', 'b', 'c', 'old', 'new', controlled_exception=enabled)

    def test_no_implicit_launch(self):
        with self.assertRaises(ValueError):
            self.invoke(False)
        self.pre.assert_not_called()
        self.run_probe.assert_not_called()

    def test_only_private_probe_entries_and_observed_call_sites(self):
        stamp = self.invoke()
        self.assertEqual(stamp, digest(self.report))
        report = json.loads(self.report.read_bytes())
        self.assertFalse(report['release_accepted'])
        self.assertEqual(report['call_rvas'], fixture.EXPECTED)
        self.assertEqual([row['function'] for row in report['frames']], fixture.SYMBOLS)
        self.assertNotEqual(report['probe']['public_rvas'], report['call_rvas'])
        self.assertEqual(report['probe']['library_objects'], 2)

    def test_wrong_dock_graph_never_links(self):
        self.pair.edges['lab_dock'].objects.remove(DOCK)
        with self.assertRaisesRegex(ValueError, 'Dock link'):
            self.invoke()
        self.link.assert_not_called()
        self.run_probe.assert_not_called()

    def test_wrong_pdb_stops_before_launch(self):
        self.identify.side_effect = ValueError('wrong identity')
        with self.assertRaisesRegex(ValueError, 'identity'):
            self.invoke()
        self.run_probe.assert_not_called()

    def test_drift_after_resolution_prevents_publication(self):
        def resolve(*args, **kwargs):
            self.paths[0].write_bytes(b'drift')
            return self.resolve_frames(*args, **kwargs)
        self.resolve.side_effect = resolve
        with self.assertRaisesRegex(ValueError, 'Changed probe'):
            self.invoke()
        self.assertFalse(self.report.exists())
