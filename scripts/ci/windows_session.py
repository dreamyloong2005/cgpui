"""Sample the current Windows x64 interactive session and power source."""
import ctypes
import os


def session():
    if os.name != 'nt' or ctypes.sizeof(ctypes.c_void_p) != 8:
        raise ValueError('Win32 session checks require 64-bit Python on Windows')
    flags = None
    # WTSINFOEXW level 1 in a 64-bit process: Level, padding, SessionId, State, SessionFlags.
    wts = ctypes.windll.wtsapi32
    data, size = ctypes.c_void_p(), ctypes.c_uint32()
    if wts.WTSQuerySessionInformationW(None, -1, 25, ctypes.byref(data), ctypes.byref(size)):
        try:
            if data.value and size.value >= 20 and ctypes.c_uint32.from_address(data.value).value == 1:
                flags = ctypes.c_uint32.from_address(data.value + 16).value
        finally:
            wts.WTSFreeMemory(data)
    power = ctypes.create_string_buffer(12)
    ac = power.raw[0] if ctypes.windll.kernel32.GetSystemPowerStatus(power) else None
    return dict(ac_line=ac, session={0: 'locked', 1: 'unlocked'}.get(flags, 'unknown'),
                remote=bool(ctypes.windll.user32.GetSystemMetrics(0x1000)))
