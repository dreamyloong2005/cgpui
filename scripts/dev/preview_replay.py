"""Run a registered assertion in a new private child. Reports are data, not command logs."""
import preview_bar_case
import preview_rollback_case
import preview_slider_case
from preview_case import Stop
from preview_client import Client
from preview_pipes import Child
from preview_replay_view import write_view


def run(exe, cwd, env, output, info, case, first, timeout_ms):
    exercise, capture = {'progress-twin-bar-v1': (preview_bar_case.exercise, True),
                         preview_slider_case.SCENE: (preview_slider_case.exercise, True),
                         preview_rollback_case.SCENE: (preview_rollback_case.exercise, False)}[case['scene']]
    parent = None if first is None else dict(run_id=first['run_id'], outcome='failed', failure=first['failure'],
                                             report_sha256=first['digest'], same_build=info['sha256'] == first['binary'])
    report = dict(protocol='CG1', run_id=output.name, recipe=case, retry_of=parent, group={},
                  tier='T2', input='TestContext', output='renderer-readback' if capture else 'state-only',
                  physical='unverified',
                  timeout_ms=timeout_ms, outcome='failed', failure=None, clean_exit=False,
                  steps=[dict(id=1, verb='windows', window=None, status='unconfirmed')])
    try:
        with Child([exe], cwd=cwd, env=env, capture=capture) as child:
            client = Client(child, case['system'], case['backend'], capture)
            report['steps'][0]['status'] = 'ok'
            try:
                exercise(client, report, first['group'] if first else {}, output)
            except Stop as stop:
                report['failure'] = str(stop)
            child.finish()
            report['clean_exit'] = True
    except (OSError, ValueError, RuntimeError) as error:
        # A failed transport or validation can invalidate the stream. Never send a follow-up command.
        cause = 'deadline' if isinstance(error, TimeoutError) else (
            'invalid-receipt' if isinstance(error, ValueError) else 'session-error')
        report['failure'] = report['failure'] or cause
        report['interruption'] = cause
    if not report['failure']:
        report['outcome'] = 'passed'
    elif report['failure'] in ('different-group', 'group-changed', 'viewport'):
        report['outcome'] = 'unverified'
    write_view(output, report)
    return report
