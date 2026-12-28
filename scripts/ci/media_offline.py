"""Linux CI: use fresh local media and a deliberately unreachable PulseAudio server."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]


def verify_mjpeg(log):
    for marker in ('MJPG color, DIB, PCM, repeat and seek OK',
                   'MJPG packet boundaries, tables and index limits OK',
                   'MJPG silent worker, seek, failure, replay and close OK',
                   'MJPG 128x80 frames=150 pcm=288000 seek=100 EOS OK'):
        if log.splitlines().count(marker) != 1 or 'SKIP:' in log:
            raise ValueError(f'Missing, duplicated or skipped MJPG evidence: {marker}')


def verify_probe(log):
    marker = 'MJPG probe predicates OK input=synthetic physical_sync=untested'
    if log.splitlines().count(marker) != 1 or 'SKIP:' in log:
        raise ValueError('Missing or duplicate synthetic probe check')


def verify(decode, offline):
    # mcpp reports skipped programs as successful. Require evidence from
    # both real decoders and the failed-output branch, not just exit codes.
    if any(line.startswith('media.suspend ') for log in (decode, offline) for line in log.splitlines()):
        raise ValueError('Unexpected live output suspend in offline tests')
    for marker in ('AVI 320x180 duration_us=6000000 DIB/PCM, seek, cancellation and EOS OK',
                   'sndfile: "sync.wav"', 'sndfile: "sync.flac"',
                   'sndfile: PCM, seek, EOS and cancellation OK; no audio device tested'):
        if decode.splitlines().count(marker) != 1:
            raise ValueError(f'Missing or duplicate decoder evidence: {marker}')
    expected = 'media.offline unavailable=2 source_retained=1 autoplay_cancelled=1'
    if offline.splitlines().count(expected) != 1 or 'default_reopened=' in offline:
        raise ValueError('Expected failed output retry only, without a live device')


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--profile', choices=('dev-lines', 'release'), default='dev-lines',
                        help='mcpp profile for all suites (default: dev-lines)')
    args = parser.parse_args(argv)
    if not sys.platform.startswith('linux'):
        parser.error('Linux is required for the offline decoder gate')

    with TemporaryDirectory(prefix='cgpui-media-') as folder:
        fixture = Path(folder).resolve() / 'sync'
        env = {k: v for k, v in os.environ.items()
               if not k.startswith('CGPUI_') and k not in ('DISPLAY', 'WAYLAND_DISPLAY')}
        # These suites need no X server. Suppress the test wrapper's Xvfb
        # startup as well as any inherited opt-in to real audio playback.
        env.update(CGPUI_TEST_DISPLAY='session', CGPUI_MEDIA_FIXTURE=str(fixture),
                   PULSE_SERVER='unix:/dev/null/cgpui-ci')

        def run(*args):
            try:
                log = subprocess.run(list(args), cwd=ROOT, env=env, check=True, text=True,
                                     stdout=subprocess.PIPE, stderr=subprocess.STDOUT).stdout
            except subprocess.CalledProcessError as error:
                print(error.stdout, flush=True)
                raise
            print(log, flush=True)
            return log

        run('pkg-config', '--exists', 'sndfile', 'libpulse')
        run(sys.executable, '-B', 'scripts/dev/media_fixture.py', '--output', fixture)
        run('flac', '--silent', '-o', fixture / 'sync.flac', fixture / 'sync.wav')
        test = ['bash', 'scripts/dev/test.sh', '--profile', args.profile, '-p']
        decode = run(*test, 'tests/media')
        mjpeg = fixture.with_name('mjpeg')
        run(sys.executable, '-B', 'scripts/dev/media_fixture.py', '--mjpeg', '--output', mjpeg)
        env['CGPUI_MJPEG_FIXTURE'] = str(mjpeg)
        verify_mjpeg(run(*test, 'tests/media_mjpeg'))
        del env['CGPUI_MJPEG_FIXTURE']
        verify_probe(run(*test, 'tests/media_player', 'mjpeg_probe'))
        offline = run(*test, 'tests/media_player', 'pulse_offline')
        verify(decode, offline)


if __name__ == '__main__':
    main()
