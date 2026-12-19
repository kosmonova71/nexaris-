#!/usr/bin/env python3
"""
Nexaris DE Migration Toolkit - D-Bus Renaming
Phase 5: Runtime namespaces

Handles D-Bus service name and object path renaming from org.nexaris.* to org.nexaris.*
"""

import re
import sys
import os

def rename_dbus_services(filepath):
    """Rename D-Bus service names from org.nexaris  to org.nexaris."""
    try:
        with open(filepath, 'r', encoding='utf-8', errors='replace') as f:
            content = f.read()
    except (IOError, OSError) as e:
        # Skip binary files, build directories, etc.
        return False
    
    changes = 0
    
    # Pattern 1: D-Bus service names like "org.nexaris.SessionManager"
    content, count = re.subn(r'org\.nexaris \.([A-Z][a-zA-Z0-9]*)', r'org.nexaris.\1', content)
    changes += count
    
    # Pattern 2: D-Bus activation service files
    # Format: <bus_name>=<exec_path>
    content, count = re.subn(r'org\.nexaris \.', 'org.nexaris.', content)
    changes += count
    
    # Pattern 3: D-Bus object paths starting with /org/nexaris/
    content, count = re.subn(r'/org/nexaris', '/org/nexaris', content)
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
        print("Usage: rename-dbus.py <file_or_directory>...")
        sys.exit(1)
    
    targets = sys.argv[1:]
    
    for target in targets:
        if not os.path.exists(target):
            print(f"Warning: {target} does not exist, skipping")
            continue
        
        if os.path.isfile(target):
            if rename_dbus_services(target):
                print(f"  Renamed D-Bus references in {target}")
        elif os.path.isdir(target):
            for root, dirs, files in os.walk(target):
                # Skip builddir_installer and similar binary dirs
                dirs[:] = [d for d in dirs if not d.startswith('builddir')]
                for fname in files:
                    fpath = os.path.join(root, fname)
                    if rename_dbus_services(fpath):
                        print(f"  Renamed D-Bus references in {fpath}")
    
    print("D-Bus renaming complete. Verify D-Bus configuration!")

if __name__ == '__main__':
    main()
