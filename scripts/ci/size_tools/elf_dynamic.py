"""Parse the direct dependencies and search paths reported by GNU readelf -Wd."""
import re


def tags(output):
    entries = []
    for row in output.splitlines():
        if re.search(r'\((?:NEEDED|RPATH|RUNPATH|SONAME)\)', row):
            match = re.search(r'\((NEEDED|RPATH|RUNPATH|SONAME)\)[^[]*\[([^\]]+)\]\s*$', row)
            if not match:
                raise ValueError('Unrecognized readelf dynamic tag')
            entries.append([match[1], match[2]])
    if not any(tag == 'NEEDED' for tag, _ in entries):
        raise ValueError('Missing ELF dependencies')
    return entries


def needed(entries):
    return [value for tag, value in entries if tag == 'NEEDED']
