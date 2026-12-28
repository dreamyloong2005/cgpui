"""Project WPT manifest leaves to file records without guessing from extensions."""
from hashlib import sha1

from . import corpus, pinned_manifest, reference_manual


def _leaves(tree, prefix=""):
    for name, value in tree.items():
        if isinstance(value, dict):
            yield from _leaves(value, prefix + name + "/")
        else:
            yield prefix + name, value


def _record(name, kind, items):
    urls, references, variants = [], [], []
    if kind != "support":
        for item in items:
            url = "/" + (item[0] or f"{corpus.FLEX}/{name}")
            refs = item[1] if kind in ("reftest", "print-reftest") else []
            variants.append(dict(url=url, references=refs, metadata=item[-1]))
            urls.append(url)
            references.extend(refs)
    return dict(type=kind, manifest_type=kind, urls=urls, references=references,
                variants=variants, tentative=".tentative." in name)


def inventory(folder, names, manifest=None):
    items = pinned_manifest.load(folder.parents[1], manifest)
    records = {}
    for kind, group in items.items():
        for name, (blob, *variants) in _leaves(group["css"]["css-flexbox"]):
            if name in records:
                raise ValueError(f"duplicate WPT source: {name}")
            data = (folder / name).read_bytes()
            if sha1(b"blob %d\0" % len(data) + data).hexdigest() != blob:
                raise ValueError(f"WPT source differs from manifest: {name}")
            records[name] = _record(name, kind, variants)
            if kind in ("manual", "visual"):
                records[name]["review"] = reference_manual.review(name, kind, data)
    if sorted(names) != sorted(records):
        raise ValueError("expected every Flexbox source exactly once, including support files")
    pinned_manifest.verify(records)
    return dict(sorted(records.items()))
