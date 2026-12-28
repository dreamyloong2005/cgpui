"""Opt-in secondary local build directory for the four MSVC trials."""
import ctypes
import os
from pathlib import Path
import re
import stat


def _fixed_drive(path):
    if os.name != 'nt':  # Portable source-selection fixtures; the CLI requires native Windows.
        return True
    if not re.fullmatch(r'[A-Za-z]:', path.drive):
        return False
    return ctypes.windll.kernel32.GetDriveTypeW(path.anchor) == 3  # DRIVE_FIXED


def trial_name(label):
    if (label != Path(label.name) or not re.fullmatch(r'[a-zA-Z0-9][a-zA-Z0-9_-]{0,47}', label.name)
            or re.fullmatch(r'CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9]', label.name, re.I)):
        raise ValueError('Use one simple trial name with --scratch-build')
    return label


def siblings(checkout, trial, output, scratch_build):
    def child(label):
        if scratch_build is None:
            return checkout / 'build' / trial_name(label)
        return scratch_destination(checkout, scratch_build, label)

    folder, out = child(trial), child(output)
    if folder.resolve(strict=True) != folder or not folder.is_dir():
        raise ValueError('Expected an existing local trial directory without redirects')
    if os.path.lexists(out):
        raise FileExistsError(f'Use a new destination: {out}')
    return folder, out


def scratch_destination(checkout, parent, label):
    # The flag names the existing parent, not an arbitrary output path.
    # Never resolve a supplied junction and then adopt its destination.
    if (not parent.is_absolute() or parent.name != 'build' or '..' in parent.parts
            or parent.is_relative_to(checkout) or checkout.is_relative_to(parent)
            or not _fixed_drive(parent)):
        raise ValueError('Use an absolute local build/ directory outside the checkout')
    trial_name(label)
    # Check ancestors before touching any of their descendants.
    for component in (*reversed(parent.parents), parent):
        info = component.lstat()
        if (not stat.S_ISDIR(info.st_mode)
                or getattr(info, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT):
            raise ValueError('Expected an existing ordinary build/ directory with no redirects')
    if parent.resolve(strict=True) != parent:
        raise ValueError('Unexpected scratch directory alias')
    return parent / label
