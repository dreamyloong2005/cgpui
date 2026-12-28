"""Validate the complete WPT v9 Flexbox subtree before selecting any subset."""
from hashlib import sha256
import json
from pathlib import Path
import tempfile

from wpt_manifest_urls import css_items
from . import corpus, manifest_generator

# Canonical items include blob IDs, all URL variants, match/mismatch and fuzzy
# metadata. TYPES independently protects the projection used by the runner.
ITEMS = "b47f54074840812cde88710fbf6ac03e5706f6e23eef7aa363410a8975100224"
TYPES = "8c92d872cfeb2816831dac269fb961fed50109244afe58f8f390dc77b59deb2f"
AUTOMATIC = frozenset(("testharness", "reftest", "print-reftest", "crashtest"))


def canonical(doc):
    if doc.get("version") != 9 or doc.get("url_base") != "/":
        raise ValueError("expected WPT v9 MANIFEST.json at /")
    # A full upstream manifest and one generated solely for this subtree
    # must give exactly the same result.
    items = css_items(doc["items"], "css-flexbox")
    raw = json.dumps(items, sort_keys=True, separators=(",", ":")).encode()
    if sha256(raw).hexdigest() != ITEMS:
        raise ValueError("Flexbox manifest differs from pinned paths, blobs, URLs or references")
    return items


def load(root, path=None):
    manifest = Path(path) if path is not None else corpus.CACHE / "MANIFEST.json"
    if path is not None or manifest.exists():
        return canonical(json.loads(manifest.read_bytes()))
    doc = manifest_generator.generate(root)
    items = canonical(doc)
    with tempfile.TemporaryDirectory(dir=corpus.CACHE) as tmp:
        pending = Path(tmp) / "MANIFEST.json"
        pending.write_text(json.dumps(doc, sort_keys=True, indent=1), encoding="utf-8")
        pending.replace(manifest)
    return items


def verify(files):
    raw = "".join(f"{name}\t{files[name]['type']}\n" for name in sorted(files))
    if sha256(raw.encode()).hexdigest() != TYPES:
        raise ValueError("Flexbox file types disagree with the pinned WPT manifest")
