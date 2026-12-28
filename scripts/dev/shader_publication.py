"""Publish a trusted offline package last, rolling back its adjacent receipt on failure."""
import os
from pathlib import Path
import shutil
import stat


def publish(output: Path, meta: Path, destination: Path) -> None:
    receipt = destination.with_suffix(destination.suffix + '.json')
    # Serialize only the two renames, not compilation. A stale reservation
    # may hold the last good receipt, so never take over or delete one.
    reservation = destination.with_name('.' + destination.name + '.publishing')
    previous = reservation / 'previous.json'
    reservation.mkdir()
    preserve = False
    try:
        try:
            existing = receipt.lstat()
        except FileNotFoundError:
            existing = None
        if existing is not None:
            if not stat.S_ISREG(existing.st_mode):
                raise OSError(f'Expected a regular Shader receipt: {receipt}')
            if os.name == 'nt' and existing.st_file_attributes & stat.FILE_ATTRIBUTE_READONLY:
                raise PermissionError(f'Read-only Shader receipt: {receipt}')
            shutil.copy2(receipt, previous)
        staged = meta.lstat()
        meta.replace(receipt)
        try:
            output.replace(destination)
        except OSError:
            # Windows can deny the rename while a reader holds the old
            # package. Do not leave its new digest attached to old bytes.
            try:
                if not os.path.samestat(staged, receipt.lstat()):
                    raise OSError(f'Shader receipt replaced by another writer: {receipt}')
                if existing is None:
                    receipt.unlink()
                else:
                    previous.replace(receipt)
            except OSError as failure:
                preserve = True
                raise OSError(f'Shader receipt rollback failed; inspect {reservation}') from failure
            raise
    finally:
        if not preserve:
            previous.unlink(missing_ok=True)
            reservation.rmdir()
