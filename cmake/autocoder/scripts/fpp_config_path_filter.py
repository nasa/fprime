#!/usr/bin/env python3
"""
fpp_config_path_filter.py:

Runs an FPP tool and reports the errors it prints against the original configuration files.

Configuration modules are built from copies of their files within the build cache. The FPP tools
thus report errors at the path of the copy. This script rewrites those paths on standard error to
the source file each copy was made from (the original, or the file overriding it). Standard output
is not changed.

Usage: fpp_config_path_filter.py <map file> <tool> [tool arguments...]

The map file lists pairs of lines: the build cache path followed by its source path.
"""

import os
import re
import subprocess
import sys


def load_map(map_file):
    """Load the build cache path to source path mapping; empty when the map file is not available"""
    try:
        with open(map_file, "r") as file_handle:
            lines = file_handle.read().splitlines()
    except OSError:
        return {}
    mapping = {}
    for destination, source in zip(lines[0::2], lines[1::2]):
        mapping[destination] = source
        # FPP tools report resolved paths
        mapping[os.path.realpath(destination)] = source
    return mapping


def rewrite(text, mapping):
    """Replace each build cache path within text with its source path"""
    if not mapping:
        return text
    paths = sorted(mapping.keys(), key=len, reverse=True)
    pattern = re.compile(
        "(?:" + "|".join(re.escape(path) for path in paths) + r")(?![\w.\-])"
    )
    return pattern.sub(lambda match: mapping[match.group(0)], text)


def main():
    """Main program entry point"""
    if len(sys.argv) < 3:
        print("[ERROR] Supply map file then tool", file=sys.stderr)
        return 1
    process = subprocess.run(
        sys.argv[2:], stderr=subprocess.PIPE, text=True, errors="replace"
    )
    sys.stderr.write(rewrite(process.stderr, load_map(sys.argv[1])))
    return process.returncode


if __name__ == "__main__":
    sys.exit(main())
