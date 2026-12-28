"""Cross-check all Grid source types against the pinned WPT v9 manifest."""
from hashlib import sha256
import json

from wpt_manifest_urls import css_items

# Generated independently with tools/manifest at tree
# 437411b68f22ab00ff42359d941235123a5b0360, one manifest item per path.
# TYPES covers every path/type; ITEMS also covers blob hashes, URLs, match
# relations and metadata. No code from the supplied checkout is imported.
TYPES = "68ecb4e2be2b785bcf2f236c809dc7514856545e38fcbb080103081f809111e3"
ITEMS = "db825f9884ad6b0ab5ff8a31ddf26e56828b8b4f9d33f6c11146a0c0911eae0b"
AUTOMATIC = {"reftest", "print-reftest", "testharness", "crashtest"}


def _types(files):
    for name, row in files.items():
        kind = row["type"]
        if kind == "testharness" and not row.get("harness_script"):
            # A mention of testharness.js in prose is not a test. Require
            # the independent manifest digest before changing selection.
            kind = "support"
        elif kind == "geometry":
            if not row.get("harness_script"):
                raise ValueError("checkLayout without testharness: " + name)
            kind = "testharness"
        elif kind == "reference":
            kind = "support"
        elif kind == "unclassified" and row.get("spec_link"):
            kind = "visual"
        elif kind == "reftest" and "-print." in name:
            kind = "print-reftest"
        yield name, kind


def _verify_json(path):
    # Only the Grid subtree is pinned, not the rest of a full MANIFEST.json.
    doc = json.loads(path.read_bytes())
    if doc.get("version") != 9 or doc.get("url_base") != "/":
        raise ValueError("expected a WPT v9 manifest at /")
    items = css_items(doc["items"], "css-grid")
    canonical = json.dumps(items, sort_keys=True, separators=(",", ":"))
    if sha256(canonical.encode()).hexdigest() != ITEMS:
        raise ValueError("WPT Grid manifest differs: check revision, variants, URLs and references")


def verify(files, path=None):
    types = dict(_types(files))
    canonical = "".join(f"{name}\t{types[name]}\n" for name in sorted(types))
    if sha256(canonical.encode()).hexdigest() != TYPES:
        raise ValueError("Grid source types disagree with the pinned WPT manifest")
    if path is not None:
        _verify_json(path)
    for name, kind in types.items():
        row = files[name]
        row["manifest_type"] = kind
        if kind == "visual":
            row["type"] = "visual"
        if kind == "support" and row["type"] != "reference":
            row["type"] = "support"
        if (kind in AUTOMATIC or kind == "visual") != (row["type"] not in ("support", "reference")):
            raise ValueError("incorrect WPT selection: " + name)
