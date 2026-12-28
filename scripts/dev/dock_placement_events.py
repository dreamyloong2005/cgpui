"""Exact single-process evidence for Dock window-manager placement commands."""
import re

STATES = ('normal', 'minimized', 'maximized', 'fullscreen')
BACKENDS = {'win32': ('dx12', 'vulkan'), 'x11': ('vulkan',), 'cocoa': ('metal',)}


def check(log: str, system: str, backend: str, state: str) -> str:
    if backend not in BACKENDS.get(system, ()) or state not in STATES:
        raise ValueError('Unsupported Dock system, renderer or placement state')
    # Each process must terminate every event, including its final confirmation.
    # splitlines() alone also treats bare CR and Unicode separators as newlines.
    if not log.endswith('\n'):
        raise ValueError('Unterminated Dock placement event')
    lines = log.replace('\r\n', '\n')[:-1].split('\n')
    if len(lines) < 4:
        raise ValueError('Incomplete Dock placement log')
    adapter = re.fullmatch(r'dock\.placement adapter=([^\s=\x00]+(?: [^\s=\x00]+)*) software=0', lines[1])
    if not adapter:
        raise ValueError('Missing Dock hardware adapter or unexpected software renderer')
    reload = 'immediate' if state == 'normal' else 'deferred'
    expected = [
        f'dock.placement system={system} backend={backend} target={state} physical=unverified',
        lines[1],
        f'dock.placement observed=target reload={reload}',
    ]
    if system == 'win32' and state in ('minimized', 'maximized'):
        expected.append('dock.placement normal_position=unchanged')
    if state != 'normal':
        expected.append('dock.placement held=restore requesting=normal')
    expected.append(f'dock.placement ok target={state} returned=normal reuse=ok bounds=ok '
                    'viewport=ok tabs=5+1 undo=ok physical=unverified')
    if lines != expected:
        raise ValueError(f'Unexpected or out-of-order Dock placement events for {system}/{backend}/{state}')
    return adapter[1]
