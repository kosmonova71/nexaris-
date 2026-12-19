#!/usr/bin/env python3
import os

nexaris-_dir = "/home/shadowyfigure/nexaris-"

# Walk through all directories and find those starting with 'nexaris-'
print("=== Directories starting with 'nexaris-' or 'nexaris-': ===")
for root, dirs, files in os.walk(nexaris-_dir):
    for d in dirs:
        full_path = os.path.join(root, d)
        rel_path = os.path.relpath(full_path, nexaris-_dir)
        if d.lower().startswith('nexaris-'):
            print(f"DIR: {rel_path}")
    
    # Also check files
    for f in files:
        full_path = os.path.join(root, f)
        rel_path = os.path.relpath(full_path, nexaris-_dir)
        if f.lower().startswith('nexaris-'):
            print(f"FILE: {rel_path}")

print("\n=== All first-level directories: ===")
for item in os.listdir(nexaris-_dir):
    full_path = os.path.join(nexaris-_dir, item)
    if os.path.isdir(full_path):
        print(item)