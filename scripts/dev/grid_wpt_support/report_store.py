"""Stage WPT reports together before making the latest JSON files public."""
from hashlib import file_digest
import json
from pathlib import Path
from shutil import copyfileobj
import tempfile
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo


def _sha256(path):
    with path.open("rb") as stream:
        return file_digest(stream, "sha256").hexdigest()


def _stage(folder, filename, data):
    pending = folder / filename
    with pending.open("w", encoding="utf-8", newline="\n") as stream:
        json.dump(data, stream, ensure_ascii=False, indent=1, allow_nan=False)
        stream.write("\n")
    return pending


def _archive(folder, raw, assessment):
    # No source timestamps. Identical runs deduplicate, but different
    # assessments of identical raw bytes must not overwrite one another.
    pending = raw.with_name(raw.name + ".zip")
    with ZipFile(pending, "x") as bundle:
        for source in raw, assessment:
            info = ZipInfo(source.name)
            info.compress_type = ZIP_DEFLATED
            with source.open("rb") as data, bundle.open(info, "w") as member:
                copyfileobj(data, member)
    digest = _sha256(pending)
    archive = folder.parent / f"grid-1-2-{digest}.zip"
    if archive.exists():
        if _sha256(archive) != digest:
            raise ValueError(f"damaged Grid report archive: {archive}")
    else:
        pending.replace(archive)
    return archive


def publish(path, payload, review):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        folder = Path(tmp)
        raw = _stage(folder, path.name, payload)
        if review is None:
            raw.replace(path)
            return None
        # A second process can replace either JSON file immediately
        # after publication. Never read back a shared output path.
        side = _stage(folder, payload["summary"]["assessment_report"],
                      dict(review, raw_report=path.name, raw_sha256=_sha256(raw)))
        archive = _archive(folder, raw, side)
        raw.replace(path)
        side.replace(path.with_name(side.name))
        return archive
