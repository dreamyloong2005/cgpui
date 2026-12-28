"""Expected programs and exact completion markers for each range member."""
BASE_CASES = {
    'media_range': {
        'range_protocol_test': 'Range WAVE: grants, responses, retry cursor and revocation OK (memory transport)',
        'range_wave_test': 'Range WAVE: PCM16 44100 stereo frames=264617 seek=100 cache=65536 OK (memory transport)',
        'range_session_test': 'Range WAVE: seek, replace, close, revoke, destroy, suspend and reapprove OK (memory transport, fake output)',
    },
    'media_range_avi': {
        'range_avi_test': 'Range AVI: indexed seek, bounded reads, retry cursor and revocation OK (memory transport)',
        'range_avi_index_test': 'Range AVI: silent frames=4097 split idx1, prefix limit, PCM slices=251 windows=3 OK (memory transport)',
        'range_avi_sync_test': 'Range AVI: DIB=150 PCM=150 seek=100 EOS OK (local file transport)',
    },
    'media_http': {
        'http_wave_policy_test': 'HTTP WAVE policy: endpoint, range and response checks OK (no network)',
        'http_wave_loopback_test': 'Range WAVE HTTP: denial and cancellation OK (offline only)',
    },
    'media_http_avi': {
        'http_avi_loopback_test': 'Range AVI HTTP: denial and cancellation OK (offline only)',
    },
}
MJPEG_CASES = {
    'media_range_mjpeg': {
        'range_mjpeg_test': 'Range MJPEG: indexed packets, bounded reads, retry and revocation OK (memory transport)',
        'range_mjpeg_sync_test': 'Range MJPEG: MJPG=150 PCM=150 seek=100 EOS OK (local file transport)',
    },
    'media_http_mjpeg': {
        'http_mjpeg_loopback_test': 'Range MJPEG HTTP: denial and cancellation OK (offline only)',
    },
}
CASES = BASE_CASES | MJPEG_CASES
# The renderer is intentional in this local consumer. Its dependencies must
# never be used as evidence for any of the range-only programs.
CHECKS = CASES | {
    'media_images': {'mixed_decode_test': 'Mixed PNG, GIF, JPEG and MJPG replay OK (local file only)'},
}
LOOPBACK = {'media_http': 'wave', 'media_http_avi': 'avi', 'media_http_mjpeg': 'mjpeg'}
