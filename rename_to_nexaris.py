#!/usr/bin/env python3
import os
import re

mate_dir = "/home/shadowyfigure/MATE"

print("=== Starting Nexaris rename process ===\n")

# Step 1: Rename directories
print("Step 1: Renaming directories...")
rename_map = {
    "libmateweather-gtk4": "nexaris-weather-gtk4",
    "libmatekbd-gtk4": "nexaris-kbd-gtk4",
    "mate-menus": "nexaris-menus",
    "caja-master": "nexaris-master",
    "caja-extensions-master": "nexaris-extensions-master",
    "mate-polkit-master": "nexaris-polkit-master",
    "mate-notification-daemon-master": "nexaris-notification-daemon-master",
}

for old_name, new_name in rename_map.items():
    old_path = os.path.join(mate_dir, old_name)
    new_path = os.path.join(mate_dir, new_name)
    
    if not os.path.exists(old_path):
        print(f"  SKIP: {old_name} not found")
        continue
    
    if os.path.exists(new_path):
        print(f"  SKIP: {new_name} already exists, skipping {old_name}")
        continue
    
    print(f"  Renaming: {old_name} -> {new_name}")
    try:
        os.rename(old_path, new_path)
        print(f"    SUCCESS")
    except Exception as e:
        print(f"    ERROR: {e}")

print("Step 1 complete\n")

# Step 2: Update meson.build project names inside renamed directories
print("Step 2: Updating meson.build project names...")

meson_project_updates = {
    "nexaris-weather-gtk4": "libmateweather-gtk4 -> nexaris-weather-gtk4",
    "nexaris-kbd-gtk4": "libmatekbd-gtk4 -> nexaris-kbd-gtk4",
    "nexaris-menus": "mate-menus -> nexaris-menus",
    "nexaris-master": "caja-master -> nexaris-master",
    "nexaris-extensions-master": "caja-extensions-master -> nexaris-extensions-master",
    "nexaris-polkit-master": "mate-polkit-master -> nexaris-polkit-master",
    "nexaris-notification-daemon-master": "mate-notification-daemon-master -> nexaris-notification-daemon-master",
}

for dir_name, description in meson_project_updates.items():
    dir_path = os.path.join(mate_dir, dir_name)
    if not os.path.exists(dir_path):
        print(f"  SKIP: {dir_name} not found")
        continue
    
    meson_file = os.path.join(dir_path, "meson.build")
    if not os.path.exists(meson_file):
        print(f"  SKIP: meson.build not found in {dir_name}")
        continue
    
    print(f"  Updating: {dir_name} - {description}")
    
    with open(meson_file, 'r') as f:
        content = f.read()
    
    # Look for project( line and update project name.  Meson strings
    # are single-quoted (double quotes are a syntax error), so accept
    # either quote style and preserve it.
    lines = content.split('\n')
    new_lines = []
    for line in lines:
        m = re.match(r"^(\s*project\(\s*)(['\"])([^'\"]+)\2", line)
        if m:
            old_project = m.group(3)
            # Skip if it's already nexaris
            if old_project.startswith('nexaris') or old_project.startswith('Nexaris'):
                new_lines.append(line)
            else:
                # Replace mate with nexaris in project name
                new_project = old_project.replace('mate', 'nexaris')
                new_line = (line[:m.start(3)] + new_project +
                            line[m.start(3) + len(old_project):])
                new_lines.append(new_line)
                print(f"    Updated project: {old_project} -> {new_project}")
        else:
            new_lines.append(line)
    
    with open(meson_file, 'w') as f:
        f.write('\n'.join(new_lines))

print("Step 2 complete\n")

# Step 3: Update file contents for "Mate" -> "Nexaris" references
# WARNING: blanket mate_->nexaris_ replacement in .c/.h files renames
# internal identifiers (mate_panel_applet_*, includes of
# mate-*.h files, ...) without renaming the files/headers on disk,
# which breaks the build tree-wide.  Only run this for branding-only
# renames in a tree whose file names have already been renamed.
print("Step 3: Updating file contents for Mate -> Nexaris references...")

find_replace_pairs = [
    ("MATE", "Nexaris", [".c", ".h", ".md", ".xml", ".in"]),
    ("mate_", "nexaris_", [".c", ".h"]),
    ("mate-", "nexaris-", [".c", ".h"]),
]

for find_pat, replace_pat, file_types in find_replace_pairs:
    for root, dirs, files in os.walk(mate_dir):
        if '.git' in dirs:
            dirs.remove('.git')
        
        for fname in files:
            if any(fname.endswith(ft) for ft in file_types):
                fpath = os.path.join(root, fname)
                try:
                    with open(fpath, 'r', encoding='utf-8', errors='replace') as f:
                        content = f.read()
                    
                    new_content = content.replace(find_pat, replace_pat)
                    
                    if new_content != content:
                        with open(fpath, 'w', encoding='utf-8') as f:
                            f.write(new_content)
                        print(f"  Updated: {os.path.relpath(fpath, mate_dir)}")
                except Exception as e:
                    print(f"  Error processing {fpath}: {e}")

print("Step 3 complete\n")
print("=== Rename process complete ===")