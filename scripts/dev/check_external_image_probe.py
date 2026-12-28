"""Verify S6 external images with Vulkan synchronization validation or Win32 DX12."""
import argparse
import os
from pathlib import Path
import re
import sys

from external_image_events import sample, rejected, publication_events, verify
from external_queue_events import queue_events
from external_dx12_probe import run_dx12
from vulkan_probe import require_validation, run


def check(log: str, surface=None, allow_software=False, recovery=False, queue=False) -> None:
    if queue and (allow_software or recovery):
        raise ValueError('Independent queue validation is a separate hardware-only mode')
    require_validation(log)
    lines = log.splitlines()
    # Loader stderr may be interleaved differently from buffered probe stdout.
    layer = 'Inserted device layer "VK_LAYER_KHRONOS_validation"'
    activations = sum(layer in line for line in lines)
    if not queue and activations < 2:
        raise ValueError('Missing Khronos validation activation for both Vulkan devices')
    prefixes = ('surface=', 'external.', 'external mismatch', 'scene3d.external', 'External image recovery')
    if queue:
        prefixes += ('Queue ', 'Frame ')
    events = [line for line in lines if line.startswith(prefixes)]
    if recovery:
        if allow_software or surface not in (None, 'win32'):
            raise ValueError('Simulated Vulkan recovery requires Win32 hardware')
        expected = (
            sample(5), *rejected('expired'), sample(9), sample(5),
            r'External image recovery mode=simulated-vulkan-submit-loss adapter=\S.* '
            r'generation=1->2 expired=1 retired=5',
        )
    else:
        device = re.fullmatch(r'surface=(win32|x11|wayland) requested=vulkan actual=1 '
                              r'adapter=\S.* software=([01]) fallback=', events[0]) if events else None
        surfaces = (surface,) if isinstance(surface, str) else surface
        if not device or (surfaces and device[1] not in surfaces) or (device[2] == '1' and not allow_software):
            raise ValueError('Expected the requested Vulkan surface and device without fallback')
        events = events[1:]
        expected = queue_events(device[1], activations) if queue else publication_events(vulkan=True)
    verify(events, expected)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('probe', type=Path)
    parser.add_argument('--dx12', action='store_true', help='Use DX12 on Win32 hardware instead of Vulkan')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--allow-software', action='store_true')
    mode.add_argument('--recovery', action='store_true', help='Win32 controlled device recovery only')
    mode.add_argument('--queue', action='store_true', help='Independent producer queue on hardware')
    args = parser.parse_args(argv)
    if args.dx12:
        if sys.platform != 'win32' or args.allow_software:
            parser.error('--dx12 requires Win32 hardware')
        return run_dx12(args.probe, queue=args.queue, recovery=args.recovery)
    surface = 'win32' if sys.platform == 'win32' else os.environ.get('CGPUI_LINUX_BACKEND')
    if surface == 'auto':
        surface = None
    if args.recovery and sys.platform != 'win32':
        parser.error('--recovery requires Win32')
    arguments = ['--allow-software'] if args.allow_software else []
    if args.recovery:
        arguments = ['--recovery']
    label = 'S6 external simulated recovery' if args.recovery else 'S6 external'
    if args.queue:
        if sys.platform != 'win32':
            if sys.platform != 'linux' or surface not in (None, 'x11', 'wayland'):
                parser.error('--queue requires Win32, X11 or Wayland')
            surface = surface or ('x11', 'wayland')
        label, arguments = 'S6 external independent queue', ['--queue']
    return run(label, args.probe, arguments,
               lambda log: check(log, surface, args.allow_software, args.recovery, args.queue))


if __name__ == '__main__':
    sys.exit(main())
