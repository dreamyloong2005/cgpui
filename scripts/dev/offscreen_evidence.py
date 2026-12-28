"""Native offscreen device and diagnostic policy for exactly one ordered probe sequence."""
import re

from offscreen_backends import SURFACES


def verify_events(log, label, producer, expected, backend, *, allow_software, surface, wrong_target):
    if backend == 'metal' and (allow_software or not wrong_target):
        raise ValueError(f'{label} Metal requires hardware and a wrong target')
    verify_records(log, label, (producer,), expected, backend, allow_software=allow_software, surface=surface)


def verify_records(log, label, producers, expected, backend, *, allow_software, surface):
    allowed = SURFACES.get(backend, ())
    if not allowed or (surface is not None and surface not in allowed) or (backend == 'metal' and allow_software):
        raise ValueError(f'Invalid {label} backend or surface')
    if re.search(r'\b(?:validation (?:error|warning)|failed assertion|MTLCommandBufferError\w*|'
                 r'(?:mesh|compute|graph(?:\.target)?) mismatch|'
                 r'(?:Metal|MTL\w*|D3D12|DXGI)\b.*\b(?:error|failed|failure|warning))\b', log, re.I):
        raise ValueError(f'Device diagnostics or mismatched pixels in {label} log')

    # Loader messages may interleave. Never silently splice two probe runs.
    prefixes = ('surface=', label + ' ', *(name + suffix for name in producers for suffix in ('.', ' ')))
    events = [line for line in log.splitlines()
              if line.lstrip().startswith(prefixes) or '.retirement stage=' in line]
    device = (rf'surface=(\w+) requested={backend} actual={backend} adapter=[^\s=]+(?: [^\s=]+)* '
              r'generation=1 software=([01]) fallback=')
    match = re.fullmatch(device, events[0]) if events else None
    if (not match or match[1] not in allowed or (surface is not None and surface != match[1])
            or (match[2] == '1' and not allow_software)):
        raise ValueError(f'Unexpected {label} surface, adapter or software policy')
    if len(events) != len(expected) + 1:
        raise ValueError(f'Missing or duplicate {label} events')
    for index, (pattern, event) in enumerate(zip(expected, events[1:]), 1):
        if not re.fullmatch(pattern, event):
            raise ValueError(f'Unexpected {label} event {index}: {event!r}; expected {pattern}')
