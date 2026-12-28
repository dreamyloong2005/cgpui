"""Compare Win32 image captures and exercise Studio; never certify physical input."""
from hashlib import file_digest
from pathlib import Path
import re

from windows_session import session

from . import svg_native as native
from .studio_msvc_files import digest
from .svg_targets import NAMES, PROBES, STUDIO


def probe(text, device):
    """Check the ordered native.cpp scenario, including an actual media resume."""
    ms = r'[0-9]+(?:\.[0-9]+)?(?:e[+-]?[0-9]+)?'
    slow = re.compile(r'slow_frame=\d+ phase=[a-z_-]+' + ''.join(
        f' {stage}_ms={ms}' for stage in ('total', 'pacing', 'prep', 'acquire', 'record', 'submit', 'present')))
    rows = [row for row in text.splitlines() if not slow.fullmatch(row)]
    if len(rows) != 10 or rows[0] != f"studio requested_backend={device['backend']} requested_system=win32":
        raise ValueError('Unexpected Studio backend or scenario')

    def values(index, pattern):
        match = re.fullmatch(pattern, rows[index])
        if not match:
            raise ValueError(f'Incomplete Studio scenario at step {index}')
        return tuple(map(int, match.groups()))

    adapter = re.escape(device['adapter'])
    scale = re.escape(f"{device['scale']:g}")
    cells, vertices = values(1, rf'{adapter} software=0 system=win32 scale={scale} '
                                rf'first_data_ms={ms} cells=(\d+) vertices=(\d+)')
    values(2, rf'first_pdf_ms={ms} pages=300 markdown_blocks=10000')
    uploads, renders = values(3, rf'field_ready_ms={ms} tile_uploads=(\d+) scene_renders=(\d+)')
    movie = r' muted=1 played=(\d+) pts_us=(\d+) uploads=(\d+) dropped=\d+ underruns=\d+'
    played, pts, images = values(4, 'media=playing' + movie)
    marker, ocean, page = values(5, r'marker_pixels=(\d+) ocean_pixels=(\d+) page_pixels=(\d+)')
    hidden, paused = values(6, r'media=hidden ticking=0 played=(\d+) pts_us=(\d+)')
    tiles, deferred, rounds, map_wakes, pdf_wakes, map_peak, pdf_peak = values(
        7, r'shared_slots=1 tiles=(\d+) pages=1 deferred=(\d+) rounds=(\d+) '
           r'idle_uploads=0 map_wakes=(\d+) pdf_wakes=(\d+) map_peak=(\d+) pdf_peak=(\d+)')
    resumed, now, sent = values(8, 'media=resumed' + movie)
    frames, = values(9, 'studio input=injected physical=unverified grid=ok chart=ok float=ok restore=ok '
                        'dates=ok markdown=ok pdf=ok map=ok 3d=ok budget=ok '
                        rf'frames=(\d+) frame_p50_ms={ms} frame_p95_ms={ms} max_frame_ms={ms} total_ms={ms}')
    if (not 0 < frames <= 1500 or min(cells, vertices, uploads, renders, map_wakes, pdf_wakes, pdf_peak) < 1
            or not 0 < map_peak <= 32 * 1024 * 1024
            or not (16 <= marker <= 25 and 20 <= ocean <= 25 and 20 <= page <= 25)
            or not (0 < tiles == deferred == rounds - 1)):
        raise ValueError('Incomplete Studio render, composition or shared budget')
    if not (0 < played <= hidden < resumed and 160000 <= pts <= paused <= now - 160000 and 0 < images < sent):
        raise ValueError('Incomplete Studio media progression')
    return dict(frames=frames, rounds=rounds, marker_pixels=marker, ocean_pixels=ocean, page_pixels=page,
                resumed_pts_us=now, map_wakes=map_wakes, pdf_wakes=pdf_wakes, map_peak=map_peak, pdf_peak=pdf_peak)


def hashes(inputs):
    result = {}
    for key, path in inputs.items():
        if key != 'CGPUI_TEST_AUDIO':
            with Path(path).open('rb') as stream:
                result[key] = file_digest(stream, 'sha256').hexdigest()
    return result


def captures(root, backend, variants, run):
    folder = root / backend
    folder.mkdir()
    case = dict(traces={})
    for workload, program in PROBES.items():
        runs = case['traces'][workload] = {}
        for variant in variants:
            log = folder / f'{workload}-{variant}-pixels.txt'
            raw = log.with_suffix('.pixels')
            run(root / variant / (program + '.exe'), log, [backend, 'pixels', raw])
            device, _ = native.parse(log.read_bytes(), workload, backend, 'pixels')
            if device['software'] or not device['luid'] or case.setdefault('device', device) != device:
                raise ValueError(f'Missing or changed hardware adapter or viewport: {log}')
            capture = native.readback(raw, device)
            if case.setdefault('capture', capture) != capture:
                raise ValueError(f'Pixel mismatch in {log}')
            runs[variant] = log.name
    return case


def verify_runtime(root: Path, programs: dict) -> dict:
    """Caller verifies staged EXE digests on both sides of this matrix."""
    root = root.resolve(strict=True)
    if set(programs) != {*NAMES, STUDIO, *PROBES.values()}:
        raise ValueError('Incomplete Win32 target set')
    variants = tuple(programs['lab_studio'])
    if ('release' not in variants or any(not re.fullmatch('[a-z0-9_-]+', v) for v in variants)
            or any(set(entries) != set(variants) for entries in programs.values())):
        raise ValueError('Incomplete Win32 variant matrix')
    inputs = native.fixtures()
    fixtures = hashes(inputs)
    desktop = session()
    if desktop['remote'] or desktop['session'] != 'unlocked' or desktop['ac_line'] != 1:
        raise ValueError('Playback requires an unlocked local AC-powered Windows desktop')

    def checked_run(binary, *args, **kwargs):
        expected = programs[binary.stem][binary.parent.name]['exe_sha256']
        if digest(binary) != expected:
            raise ValueError(f'Changed playback executable before launch: {binary}')
        if session() != desktop:
            raise ValueError('Changed session or power before playback')
        native.execute(binary, *args, **kwargs)
        if session() != desktop:
            raise ValueError('Changed session or power during playback')
        if digest(binary) != expected:
            raise ValueError(f'Changed playback executable during launch: {binary}')

    cases = {}
    for backend in ('dx12', 'vulkan'):
        case = captures(root, backend, variants, checked_run)
        device = case['device']
        # Require a common hardware identity, never compare RGBA across APIs.
        if cases and any(device[k] != cases['dx12']['device'][k] for k in ('luid', 'vendor', 'adapter', 'scale')):
            raise ValueError('Changed hardware adapter or scale across backends')
        studio = case['studio'] = native.studio_runs(root, backend, inputs, device, variants=variants, run=checked_run)
        for err in (root / backend).rglob('*.err'):
            if err.stat().st_size:
                raise ValueError(f'Unexpected runtime diagnostics: {err}')
        for entry in studio.values():
            log = root / backend / 'studio' / entry['probe']
            try:
                entry['scenario'] = probe(log.read_text('utf8'), device)
            except ValueError as exc:
                raise ValueError(f'{exc}: {log}') from exc
        if hashes(inputs) != fixtures:
            raise ValueError('Changed Studio fixture')
        cases[backend] = case
    return dict(input='injected', physical_input=False, fixture_sha256=fixtures, cases=cases)
