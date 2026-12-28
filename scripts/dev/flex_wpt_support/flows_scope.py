"""Local reftest families with a single, authored reference."""
import re

LABELLED = re.compile(r"flex-(?:align-content-(?:center|end|space-around|space-between|start)|"
                      r"direction(?:-column(?:-reverse)?|-row-(?:reverse|vertical)|-modify|"
                      r"-with-element-insert)?|box-wrap|container-margin|lines/multi-line-wrap-"
                      r"(?:reverse|with)-(?:row|column)-reverse)\.html")
SOLID = re.compile(r"flex-(?:abspos-inset-(?:cross-size-001|nested-00[12])|aspect-ratio-"
                   r"(?:content-box-padding-001|cross-size-00[12]|img-row-014|intrinsic-padding-001|resize-001|"
                   r"percentage-height-stale-width)|item-(?:content-is-min-width-max-content|"
                   r"min-height-min-content-overflow|min-block-size-intrinsic-max-block-size)|"
                   r"base-size-ignores-max-width|column-reverse-multiline-item-position|cross-size-border-box-001|"
                   r"item-min-width-min-content-max-width|item-position-relative-001|margin-no-collapse|"
                   r"svg-no-intrinsic-column-001)\.html")
BASELINE = re.compile(r"flex-order-(?:last-baseline(?:-multiple)?|wrap-reverse-baseline)\.html")
MATRIX = re.compile(r"flex-container-(?:min|max)-content-001\.html")
BASIS = re.compile(r"flex-basis-011\.html")
SVG = re.compile(r"flex-item-aspect-ratio-svg-use-symbol-00[12]\.html")
INLINE = re.compile(r"flex-(?:inline|item-vertical-align|vertical-align-effect)\.html")

EDITABLE = "flex-container-line-if-empty-vertical-writing-mode.html"


def handles(name):
    families = (LABELLED, SOLID, BASELINE, MATRIX, BASIS, SVG, INLINE)
    return name == EDITABLE or any(p.fullmatch(name) for p in families)
