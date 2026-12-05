#!/usr/bin/env python3
"""Build files.json for the web client and split big files into parts.

Usage: make-manifest.py <webroot>
Scans <webroot>/etmain and <webroot>/legacy (and any other mod folders listed
below) for .pk3 files (and .wasm mod libraries such as qagame, needed for offline
play with a local server). Files larger than PART_SIZE are split into
<name>.partNNN files next to the original, which is then left out of the
manifest. Run it again whenever game files change.
"""
import json
import os
import sys

PART_SIZE = 16 * 1024 * 1024
DIRS = ['etmain', 'legacy']

root = sys.argv[1]
files = []
for d in DIRS:
    full = os.path.join(root, d)
    if not os.path.isdir(full):
        continue
    for name in sorted(os.listdir(full)):
        if not name.lower().endswith(('.pk3', '.wasm')):
            continue
        rel = f'{d}/{name}'
        size = os.path.getsize(os.path.join(full, name))
        entry = {'path': rel, 'url': rel, 'size': size}
        if size > PART_SIZE:
            parts = []
            with open(os.path.join(full, name), 'rb') as src:
                i = 0
                while True:
                    chunk = src.read(PART_SIZE)
                    if not chunk:
                        break
                    part_rel = f'{rel}.part{i:03d}'
                    with open(os.path.join(root, part_rel), 'wb') as dst:
                        dst.write(chunk)
                    parts.append({'url': part_rel, 'size': len(chunk)})
                    i += 1
            entry['parts'] = parts
            del entry['url']
        files.append(entry)

with open(os.path.join(root, 'files.json'), 'w') as f:
    json.dump({'files': files}, f, indent=1)
print(f'{len(files)} files, {sum(e["size"] for e in files) / 1048576:.0f} MB')
