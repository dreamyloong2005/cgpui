"""Blockification of a verified CSS generated-image pair."""
import re


def attach_pair(data, styles):
    # The cascade collects only a subset of pseudo styles. Require exactly
    # two bare content declarations before treating either generated box
    # as a blockified, replaced Grid item. Never use reference dimensions.
    nodes, assets = data["nodes"], data.get("images", {})
    if (len(nodes) != 1 or len(assets) != 2 or styles[0].get("display") != "grid" or
            not {"::before", "::after"} <= styles[0].keys()):
        return
    host, = nodes
    content = r'\s*\{\s*content:\s*(url\("https://wpt\.invalid/image\d+"\))\s*;\s*}\s*'
    source = re.fullmatch(r"\s*\.grid\s*\{[^{}]+}\s*\.grid::before" + content +
                          r"\.grid::after" + content, data["css"])
    if (not source or set(source.groups()) != set(assets) or host["parent"] != -1 or host["tag"] != "div" or
            host["attrs"] != {"class": "grid"} or host["text"] or "image" in host):
        raise ValueError("unsupported generated image tree")
    for key, url in zip(("::before", "::after"), source.groups(), strict=True):
        if styles[0].get(key) != dict(content=url, display="block", width="auto", height="auto", align="baseline"):
            raise ValueError("unexpected generated image style")
    for key, url in zip(("::before", "::after"), source.groups(), strict=True):
        styles[0].pop(key)
        nodes.append(dict(tag="div", parent=0, attrs={}, text="", line=host["line"], image=assets[url]))
        styles.append(dict(display="block", selected=True))
