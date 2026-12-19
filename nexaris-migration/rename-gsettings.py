#!/usr/bin/env python3
"""
Nexaris DE Migration Toolkit - GSettings Renaming
Phase 5: Runtime namespaces

Handles GSettings schema ID renaming from org.nexaris .* to org.nexaris.*
"""

import re
import sys
import os

def rename_gsettings_schemas(filepath):
    """Rename GSettings schema IDs."""
    try:
        with open(filepath, 'r', encoding='utf-8', errors='replace') as f:
            content = f.read()
    except (IOError, OSError) as e:
        # Skip binary files, build directories, etc.
        return False
    
    changes = 0
    
    # Pattern 1: GSettings schema IDs like org.nexaris.session
    content, count = re.subn(r'org\.nexaris \.([a-z][a-z0-9_]*)', r'org.nexaris.\1', content)
    changes += count
    
    # Pattern 2: GSettings relocation paths
    content, count = re.subn(r'/org/nexaris', '/org/nexaris', content)
    changes += count
    
    # Pattern 3: GKeyFile domains in Python/Vala
    # GSettings.set_schema_id("org.nexaris.xxx")
    content, count = re.subn(r'GSettings\.set_schema_id\("[^"]*"\)', 
                             lambda m: re.sub(r'org\.nexaris ', 'org.nexaris', m.group()), content)
    changes += count
    
    if changes > 0:
        try:
            with open(filepath, 'w', encoding='utf-8') as f:
                f.write(content)
        except (IOError, OSError):
            # Skip files we can't write (binary, build dirs, etc.)
            pass
        return True
    return False

def main():
    if len(sys.argv) < 2:
        print("Usage: rename-gsettings.py <file_or_directory>...")
        sys.exit(1)
    
    targets = sys.argv[1:]
    
    for target in targets:
        if not os.path.exists(target):
            print(f"Warning: {target} does not exist, skipping")
            continue
        
        if os.path.isfile(target):
            if rename_gsettings_schemas(target):
                print(f"  Renamed GSettings schemas in {target}")
        elif os.path.isdir(target):
            for root, dirs, files in os.walk(target):
                # Skip builddir_installer and similar binary dirs
                dirs[:] = [d for d in dirs if not d.startswith('builddir')]
                for fname in files:
                    fpath = os.path.join(root, fname)
                    if rename_gsettings_schemas(fpath):
                        print(f"  Renamed GSettings schemas in {fpath}")
    
    print("GSettings renaming complete. Update schema files!")

if __name__ == '__main__':
    main()
