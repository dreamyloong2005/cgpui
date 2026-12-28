"""Resolve only WPT v9's omitted default reference-test URL before pinning."""


def _references(tree, prefix):
    result = {}
    for name, value in tree.items():
        path = prefix + "/" + name
        if isinstance(value, dict):
            result[name] = _references(value, path)
            continue
        if not isinstance(value, list) or not value:
            raise ValueError("WPT manifest differs: invalid reference entry")
        result[name] = [value[0]]  # Source blob ID.
        for row in value[1:]:
            if not isinstance(row, list) or not row:
                raise ValueError("WPT manifest differs: invalid reference variant")
            # RefTest.to_json compares the URL to the native path. A default
            # URL is null on POSIX but spelled out with slashes on Windows.
            url = path if row[0] is None else row[0]
            result[name].append([url, *row[1:]])
    return result


def css_items(items, suite):
    """Project one CSS suite without mutating the generator's manifest."""
    result = {}
    for kind, tree in items.items():
        if suite not in tree.get("css", {}):
            continue
        group = tree["css"][suite]
        if kind in ("reftest", "print-reftest"):
            group = _references(group, "css/" + suite)
        result[kind] = {"css": {suite: group}}
    return result
