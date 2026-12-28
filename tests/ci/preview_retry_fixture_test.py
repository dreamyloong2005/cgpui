"""Replay remains a single registered scenario even with a modified first-run bundle."""
import json
import unittest

from preview_replay_fixture_test import PreviewFixture, script
import preview_session


class RetryTests(PreviewFixture):
    def test_explicit_grant_and_local_run_id_are_required_before_build(self):
        for options in (['--check-bar'], ['--retry-bar', 'none'], ['--allow-capture', '--check-bar', '0000000'],
                        ['--allow-capture', '--check-bar', '12xxFF'], ['--allow-capture', '--retry-bar', '../test'],
                        ['--allow-capture', '--retry-bar', '20261217T010203.000000Z-session-wayland-vulkan']):
            with self.subTest(options=options), self.assertRaises(SystemExit):
                preview_session.main(self.args + options)
        self.build.assert_not_called()
        self.transport.assert_not_called()

    def test_malformed_old_reports_cannot_launch(self):
        path, first = self.run_case(script(broken=True))
        self.build.reset_mock()
        self.transport.reset_mock()
        group = first['group']
        corrupt = [dict(outcome='passed'), dict(retry_of={}), dict(run_id='unrelated'), dict(failure='ok'),
                   dict(recipe=first['recipe'] | dict(expected_fill='FF0000')),
                   dict(recipe=first['recipe'] | dict(seed=False)), dict(recipe=first['recipe'] | dict(theme='other')),
                   dict(recipe=first['recipe'] | dict(resource_sha256='bad')),
                   dict(group=group | dict(a=group['a'] | dict(dpi=True))),
                   dict(group=group | dict(device=group['device'] | dict(software=1))),
                   dict(group={k: v for k, v in group.items() if k != 'a_image'}),
                   dict(group=group | dict(a_image=dict(size=[400, 240], encoding='srgb'))),
                   dict(steps=[]), dict(steps=first['steps'][:-1]), dict(group=[]),
                   dict(steps=first['steps'][:7] + [first['steps'][7] | dict(frames={'a': 8, 'b': 8})]
                        + first['steps'][8:])]
        raw = json.dumps(first)
        for content in [*(json.dumps(first | fields) for fields in corrupt), ' ' * 65536 + raw,
                        '{"group":{},' + raw[1:], '['*2000 + ']'*2000, 'null']:
            (path / 'report.json').write_text(content, encoding='utf-8')
            with self.assertRaises(SystemExit):
                preview_session.main(self.args + ['--allow-capture', '--retry-bar', path.name])
        self.build.assert_not_called()
        self.transport.assert_not_called()

    def test_commands_timeouts_and_markup_in_the_old_report_are_never_forwarded(self):
        old, report = self.run_case(script(), 1, '--check-bar', 'ff0000')
        report['steps'][3].update(verb='eval', window='a', argument='<script>private</script>')
        report.update(command=['private'], timeout_ms=1, executable='private')
        (old / 'report.json').write_text(json.dumps(report), encoding='utf-8')
        self.child.exchange.reset_mock()
        new, again = self.run_case(script(), 1, '--retry-bar', old.name)
        self.assertEqual(again['failure'], 'pixel-mismatch')
        self.assertEqual(again['recipe']['expected_fill'], 'FF0000')
        self.assertEqual(self.child.exchange.call_args_list[3].args[0], 'CG1 4 3000 15 7 act demo/slider left trace')
        view = (new / 'index.html').read_text(encoding='utf-8')
        self.assertIn('diff.png', view)
        self.assertIn('Content-Security-Policy', view)
        self.assertNotIn('private', str(again) + view + str(self.transport.call_args.args) + self.out.getvalue())
        with self.assertRaises(SystemExit):
            preview_session.main(self.args + ['--allow-capture', '--retry-bar', new.name])

    def test_different_adapters_dpi_or_encoding_are_not_retries_that_pass(self):
        old, _ = self.run_case(script(broken=True))
        for index, source, replacement in [(0, 'software=1', 'software=0'), (0, '475055', 'abcd'),
                                           (1, 'dpi=1', 'dpi=1.5'), (6, 'encoding=linear', 'encoding=srgb')]:
            replies = script()
            head, data = replies[index]
            replies[index] = head.replace(source, replacement), data
            root, report = self.run_case(replies, 1, '--retry-bar', old.name)
            self.assertEqual((report['outcome'], report['failure']), ('unverified', 'different-group'))
            self.assertFalse(list(root.glob('*.png')))


if __name__ == '__main__':
    unittest.main()
