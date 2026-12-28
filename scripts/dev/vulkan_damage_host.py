"""Host admission for the Windows-only damage probe. No renderer or window creation here."""
import ctypes
import os
import platform
from pathlib import Path
import sys
from uuid import UUID


def _scheme():
    ptr = ctypes.c_void_p()
    if ctypes.windll.powrprof.PowerGetActiveScheme(None, ctypes.byref(ptr)) or not ptr.value:
        raise ValueError('Active power plan unavailable')
    try:
        return str(UUID(bytes_le=ctypes.string_at(ptr, 16)))
    finally:
        ctypes.windll.kernel32.LocalFree(ptr)


def _screen():
    """Primary desktop DC facts, not an assertion of physical scanout frequency."""
    user = ctypes.windll.user32
    set_dpi = user.SetThreadDpiAwarenessContext
    set_dpi.restype = ctypes.c_void_p
    original = ctypes.c_void_p(set_dpi(ctypes.c_void_p(-4)))  # Per-monitor V2, as in the probe.
    if not original.value:
        raise ValueError('Unable to obtain device-pixel metrics')
    try:
        get_dc = user.GetDC
        get_dc.restype = ctypes.c_void_p
        dc = ctypes.c_void_p(get_dc(None))
        if not dc.value:
            raise ValueError('Primary display unavailable')
        try:
            caps = ctypes.windll.gdi32.GetDeviceCaps
            return dict(width=caps(dc, 8), height=caps(dc, 10), dpi=user.GetDpiForSystem(),
                        refresh_hz=caps(dc, 116), monitors=user.GetSystemMetrics(80))
        finally:
            user.ReleaseDC(None, dc)
    finally:
        if not set_dpi(original):
            raise ValueError('Failed to restore DPI context')


def sample():
    if sys.platform != 'win32':
        raise ValueError('The damage probe requires native Windows')
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'ci'))
    try:
        from windows_session import session
    finally:
        sys.path.pop(0)
    return dict(**session(), power_scheme=_scheme(), screen=_screen())


def admit(host):
    screen = host['screen']
    if (type(host['ac_line']) is not int or host['ac_line'] != 1
            or host['session'] != 'unlocked' or host['remote'] is not False):
        raise ValueError('Need an unlocked local AC-powered Windows session')
    if (not isinstance(host['power_scheme'], str) or not host['power_scheme']
            or any(type(screen[k]) is not int for k in ('width', 'height', 'refresh_hz', 'dpi', 'monitors'))
            or screen['width'] < 1024 or screen['height'] < 604
            or screen['refresh_hz'] <= 1 or screen['dpi'] <= 0 or screen['monitors'] <= 0):
        raise ValueError('Unknown power/display settings or a clipped benchmark window')


SETTINGS = ('CGPUI_VULKAN_DEVICE', 'VK_INSTANCE_LAYERS', 'VK_LAYER_VALIDATE_SYNC',
            'VK_LOADER_DRIVERS_DISABLE', 'VK_ICD_FILENAMES', 'VK_DRIVER_FILES')


def environment():
    return dict(os=platform.platform(), processor=platform.processor(), machine=platform.machine(),
                settings={key: os.environ.get(key) for key in SETTINGS})


def validate_environment(value):
    """Validate recorded settings without querying the machine during replay."""
    if (not isinstance(value, dict) or value.keys() != {'os', 'processor', 'machine', 'settings'}
            or not all(isinstance(value[k], str) for k in ('os', 'processor', 'machine'))
            or not isinstance(value['settings'], dict) or value['settings'].keys() != set(SETTINGS)
            or any(v is not None and not isinstance(v, str) for v in value['settings'].values())):
        raise ValueError('Invalid benchmark environment')
