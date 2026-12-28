"""Explicit optimization choices for isolated GCC Studio builds. No user-supplied flags."""
from dataclasses import dataclass
import json


@dataclass(frozen=True)
class Variant:
    opt: int | str
    lto: bool = False

    def flags(self):
        return [f'-O{self.opt}', *(['-flto'] if self.lto else [])]


CANDIDATES = {'ship-linux': Variant(2), 'ship-os': Variant('s'), 'ship-oz': Variant('z'),
              'ship-lto': Variant('s', True)}
MATRIX = {'baseline': 'release', 'o2': 'ship-linux', 'os': 'ship-os', 'oz': 'ship-oz', 'os-lto': 'ship-lto'}


def profile_settings(profile, remap):
    if profile not in CANDIDATES:
        raise ValueError('Unknown Studio optimization')
    variant = CANDIDATES[profile]
    extra = 'lto = true\n' if variant.lto else ''
    return f"""
[workspace.profile.{profile}]
opt = {json.dumps(variant.opt)}
{extra}debug = "lines"
ndebug = true
trim_paths = true
cflags = ["{remap}"]
ldflags = ["-Wl,--gc-sections"]
"""
