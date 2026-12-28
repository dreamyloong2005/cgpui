"""Additional single-file WPT dependencies for CSS Grid's cross-suite matches.

Pinned to corpus.REV. The regular tree verifier still checks each Git blob;
these checksums also protect the creation of missing files in an old cache.
"""
_SIZING = "css/css-sizing/contain-intrinsic-size/"
_SIZING_REFS = {
    "001": "958cddbad4e052a314b5e1fe27b4d38d5eb25c18f0ed316435d07c02e8e9b94f",
    "002": "592de47721d456b642c9222152f946489620014e85cd0280498c353bd7e93533",
    "003": "d53532c174a9bf62d81464aa0bb5ef57b8863d0129a10676718a4839f392598d",
    "004": "31b055b21940a214ca68c815e44584759091d7d362d1c6b8d1202be7ccbec018",
    "005": "76430269002a09b199006043fd96e30c5029528af37860907e7483bd21c9e9cf",
    "006": "02c489fc993782249fe313a4b30e2c90639d654bdbdbec99bd029995b8df4ab5",
    "007": "649591e336d3ab5ccf3666a8f52788fe63b6d5f2cf3a3a7b1c8684e789ba0d51",
    "008": "4e080213a04e7d4a9cc9b5be1ffe4f1dacdb038d6bd85f5ffc2b6cbbaf34e686",
    "012": "e612ed1990c1dbd19d1b1d4b7adacd62800d6df9b195ad639f2a70bd4241b213",
    "013": "5bf6fd7e2cf001d8bb6e640540d8332cd6221a09ee2fc2bc232e16a13bb3f665",
    "018": "e9580ec8b3c8077c9d669a9bb8da8283035d52fbf7963afcd55600f2c63198b2",
    "019": "2afa5d195a203ef3e5411849d986a80ef2fa934257eadda999f9596a6d7c0c23",
}
REFERENCES = {
    "css/css-flexbox/anonymous-flex-item-split-ref.html":
        "3481a3ce852d517de051c2b86582b210b9a12953964ed4c2f17f0f1a7c806679",
    "css/reference/blank.html":
        "e6a6d3340b0b940e028c760c75a092acd2e375f268715fcd8b1c6a64bbc56570",
    "quirks/reference/green-100px-square-no-red.html":
        "b79ed47ee0a8ef0a538684b6f593f9c3cc2025711010338d42c94af8320d1828",
    **{_SIZING + f"contain-intrinsic-size-{n}-ref.html": digest for n, digest in _SIZING_REFS.items()},
}
IMAGES = {_SIZING + "resources/dice.png": "75008d58c9f5564824e4bdef69ea6f8b1bae77cbae7d17c933e22c2a096b46bb"}
SCRIPTS = {"common/reftest-wait.js": "7d6d1d1da8fc4cdd3fa8a035ae3b136964c40c9e6bc36d28e0fd8f793bb20b46"}
ALL = REFERENCES | IMAGES | SCRIPTS
