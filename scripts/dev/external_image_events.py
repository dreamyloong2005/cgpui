"""Common Dock, publication and release evidence for the S6 hardware probes."""
import re


def sample(frame, width=32, scale=1, visible=1):
    # The reference checks the full tile plus a separate 12x12 UI marker.
    pixels = width * 24 * scale ** 2 + 144
    return (rf'external\.reference frame={frame} visible={visible} scale={scale} '
            rf'pixels={pixels} max_linear_byte_error=[01]')


def rejected(*reasons):
    return [rf'external\.rejected reason={reason}' for reason in reasons]


def publication_events(*, vulkan):
    # Only Vulkan can guarantee two distinct logical devices on one adapter.
    ownership = rejected('foreign', 'device', 'alias') if vulkan else rejected('foreign', 'alias')
    return (
        *rejected('cold-cache'), sample(0), sample(37), *ownership,
        sample(0), sample(0), sample(0), sample(37, scale=2), sample(37),
        r'external\.signal delayed=3 imports=1 uploads=1',
        sample(0, scale=2, visible=0), sample(58), *rejected('extent', 'format', 'sync', 'lease'),
        sample(0), sample(66, width=48, scale=2), r'external\.uncaptured frames=12 live=1',
        sample(90, width=48), sample(0, width=48), sample(0), r'external\.exit live=0',
        r'external\.retirement created=22 retired=22 recorded=18 errors=0',
        r'scene3d\.external: Dock, publication, rejection and retirement passed',
    )


def verify(events, expected):
    if len(events) != len(expected):
        raise ValueError(f'Expected {len(expected)} external image events, got {len(events)}')
    for pattern, event in zip(expected, events):
        if not re.fullmatch(pattern, event):
            raise ValueError(f'Unexpected external image event: {event}; expected {pattern}')
