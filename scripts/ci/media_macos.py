"""macOS offline media checks: decode, PCM ring, HAL observation and probe predicates only."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

from media_offline import ROOT, verify_mjpeg, verify_probe


def require(log, *markers):
    lines = log.splitlines()
    if 'SKIP:' in log or any(line.startswith(('media.coreaudio ', 'media.rate ', 'media.reopen ', 'media.suspend ',
                                             'media.devices ', 'media.watch ')) for line in lines):
        raise ValueError('Skipped or unexpected playback test in macOS offline logs')
    for marker in markers:
        if lines.count(marker) != 1:
            raise ValueError(f'Missing or duplicate macOS media evidence: {marker}')


def verify_devices(log):
    # A headless Mac may have zero outputs. Expect an initial snapshot on each
    # cycle and one extra snapshot for each final wait that did not time out.
    lines = [line for line in log.splitlines() if line.startswith(('coreaudio.devices ', 'coreaudio.watch '))]
    if not lines:
        raise ValueError('Missing Core Audio observations')
    match = re.fullmatch(r'coreaudio\.watch cycles=4 interrupted=4 timeouts=([0-4]) notifications=(0|[1-9][0-9]{0,2})',
                         lines[-1])
    if not match:
        raise ValueError('Missing or malformed Core Audio watch result')
    timeouts, notifications = map(int, match.groups())
    if len(lines) != 9 - timeouts or not 4 - timeouts <= notifications <= 260 - timeouts:
        raise ValueError('Inconsistent Core Audio snapshot and notification counts')
    for line in lines[:-1]:
        snapshot = re.fullmatch(r'coreaudio\.devices count=(0|[1-9][0-9]{0,2})', line)
        if not snapshot or int(snapshot[1]) > 256:
            raise ValueError('Invalid Core Audio device snapshot')


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--profile', choices=('dev', 'release'), default='dev')
    args = parser.parse_args(argv)
    if sys.platform != 'darwin':
        parser.error('macOS is required')
    clean = {k: v for k, v in os.environ.items() if not k.startswith('CGPUI_')}

    def run(*command, expected=(), **fixture):
        try:
            log = subprocess.run(list(command), cwd=ROOT, env={**clean, **fixture}, check=True, text=True,
                                 stdout=subprocess.PIPE, stderr=subprocess.STDOUT).stdout
        except subprocess.CalledProcessError as error:
            print(error.stdout, flush=True)
            raise
        print(log, flush=True)
        require(log, *expected)
        return log

    with TemporaryDirectory(prefix='cgpui-media-macos-') as folder:
        sync = Path(folder).resolve() / 'sync'
        jpeg = sync.with_name('mjpeg')
        generator = [sys.executable, '-B', 'scripts/dev/media_fixture.py']
        run(*generator, '--output', sync, expected=(f"media.sync: {sync / 'sync.wav'} and {sync / 'sync.avi'}",))
        run(*generator, '--mjpeg', '--output', jpeg,
            expected=(f"media.sync: {jpeg / 'sync-mjpeg.avi'} (MJPG/PCM16, 150 frames)",))
        test = ['bash', 'scripts/dev/test.sh', '--profile', args.profile, '-p']
        run(*test, 'tests/media', 'audiofile', CGPUI_MEDIA_FIXTURE=str(sync),
            expected=('audiofile: WAV frames=288000, AIFF/CAF, seek, EOS and cancellation OK; no device tested',))
        run(*test, 'tests/media', 'avi_test', CGPUI_MEDIA_FIXTURE=str(sync),
            expected=('AVI 320x180 duration_us=6000000 DIB/PCM, seek, cancellation and EOS OK',))
        verify_mjpeg(run(*test, 'tests/media_mjpeg', CGPUI_MJPEG_FIXTURE=str(jpeg)))
        run(*test, 'tests/media_render',
            expected=('PCM render: bounds, planes, gain, source clock, resampling and reset OK (no device)',
                      'PCM timing: split packets, underrun, reset and queued timeout OK (no device)',
                      'PCM transfer: packets=32768 frames=1015533 OK (no device)'))
        verify_devices(run(*test, 'tests/media_player', 'coreaudio_devices'))
        verify_probe(run(*test, 'tests/media_player', 'mjpeg_probe'))
        run(*test, 'tests/media_player', 'caption_transitions',
            expected=('Caption transitions: order, stale, duplicate and early events OK (no window)',))
    print(f'media.macos profile={args.profile} programs=12 playback=untested physical_sync=untested')


if __name__ == '__main__':
    main()
