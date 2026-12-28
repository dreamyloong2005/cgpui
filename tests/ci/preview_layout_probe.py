"""Boundary checks for an isolated Win32 test preview, never another process."""
from contextlib import contextmanager
import re
import shutil

from preview_source_workspace import ROOT

BASE_LAYOUTS = ('single', 'separated', 'covered')
LAYOUTS = (*BASE_LAYOUTS, 'occluded')


def entry(text, layout, upper=False):
    if layout not in LAYOUTS:
        raise ValueError('Unknown layout')
    target = 'WindowRuntimeId{}' if layout == 'single' else 'b'
    covered = 'true' if layout in ('covered', 'occluded') else 'false'
    mask = ', &occluder' if layout == 'occluded' else ''
    edge = 'true' if upper else 'false'
    check = f'layout_checks::after(tick.runtime, {target}, {covered}, {edge}{mask})'
    for marker, replacement in (
        ('int main(', '#include "preview_layout_checks.hpp"\n#include "win32_desktop_test_support.hpp"\nint main('),
        ('auto app = Application::create();', 'cgpui_test::Win32DesktopTestLease desktop;\n'
                                              '  if (!desktop.ready()) return 4;\n'
                                              '  preview_layout::Occluder occluder;\n'
                                              '  auto app = Application::create();'),
        ('schedule_repeating_timer(10, [&]', 'schedule_repeating_timer(10, [&, b]'),
        ('if (done) return;', 'if (done) return;\n'
                             '      const auto abort_trial = [&] { done = true; (void)tick.runtime.cancel_timer(timer); '
                             'occluder.close(); pipes.close(); tick.application.quit(); };'),
        ('pipes.close();\n      tick.application.quit();', 'occluder.close(); pipes.close();\n      tick.application.quit();'),
        ('reload_trace::begin();', 'if (!layout_checks::before()) return abort_trial(); '
                                   'reload_trace::begin();'),
        ('if (!reply || pipes.send(', f'if (reply && !{check}) return abort_trial();\n'
                                      '        if (!reply || pipes.send('),
        ('&& reload_trace::save()', '&& reload_trace::save() && layout_checks::save()'),
    ):
        if text.count(marker) != 1:
            raise ValueError('Unexpected layout entry: ' + marker)
        text = text.replace(marker, replacement)
    return text


def instrument(app, text, layout, native_submit, upper=False):
    source = entry(text, layout, upper)
    manifest = app / 'mcpp.toml'
    contents = manifest.read_text('utf-8')
    prefix = '[build]\n'
    marker = prefix + ('sources = ["submit.cpp"]\n' if native_submit else '')
    if contents.count(marker) != 1 or contents.count('sources =') != int(native_submit):
        raise ValueError('Unexpected layout build manifest')
    owners = ('win32_desktop_test_support', 'preview_window_layout', 'preview_layout_checks', 'preview_occluder')
    files = (['"submit.cpp"'] if native_submit else []) + [f'"{name}.cpp"' for name in owners]
    sources = 'sources = [' + ', '.join(files) + ']\n'
    for name in owners:
        for file in (name + '.hpp', name + '.cpp'):
            shutil.copyfile(ROOT / 'tests/support' / file, app / file)
    manifest.write_text(contents.replace(marker, prefix + sources), encoding='utf-8')
    return source


def require_desktop(snapshot):
    if not snapshot or snapshot.get('remote') is not False or snapshot.get('session') != 'unlocked':
        raise RuntimeError('Controlled placement requires a local unlocked Win32 desktop')


@contextmanager
def diagnose(root):
    try:
        yield
    except (RuntimeError, OSError):
        path = root / 'layout.failed'
        if path.is_file():
            status = path.read_text('ascii')
            if re.fullmatch(r'(place|before|after) [1-9][0-9]{0,3} (geometry|overlap|hit|z-order|occluder)', status):
                raise RuntimeError('Window placement or visibility check failed: ' + status) from None
        raise


def correlate(text, rows, occluded=False):
    lines = text.splitlines()
    if not rows or len(lines) != len(rows):
        raise ValueError('Missing or truncated layout checks')
    times = []
    for line, row in zip(lines, rows, strict=True):
        if not re.fullmatch(r'[1-9][0-9]{0,3} [1-9][0-9]{0,19} [1-9][0-9]{0,19} [02]', line):
            raise ValueError('Malformed layout checks')
        number, *checks, count = map(int, line.split())
        if number != row['id'] or sum(checks) > row['outside_host_ns'] or count != (2 if occluded else 0):
            raise ValueError('Layout checks do not fit this request')
        row['occluder_checks'] = count
        row['layout_checks_ns'] = checks
        times.extend(checks)
    return dict(samples=len(times), total_ns=sum(times), peak_ns=max(times))
