#!/usr/bin/env python3
"""
Nexaris DE Migration Toolkit - Desktop Files Renaming
Phase 6: Desktop session

Handles .desktop file renaming and internal ID updates
from org.nexaris.* to org.nexaris.*
"""

import re
import sys
import os

def rename_desktop_file(filepath):
    """Rename and update a .desktop file from nexaris  to Nexaris."""
    try:
        with open(filepath, 'r', encoding='utf-8', errors='replace') as f:
            content = f.read()
    except (IOError, OSError):
        return False
    
    original_content = content
    changes = 0
    
    # Pattern 1: Update Name= and Comments to reflect nexaris
    # (we just rename the file, not translate names)
    
    # Pattern 2: Update Exec= paths if they reference nexaris 
    content, count = re.subn(r'/usr/bin/nexaris -', '/usr/bin/nexaris-', content)
    changes += count
    
    # Pattern 3: Update Comment fields with org.nexaris 
    content, count = re.subn(r'org\.nexaris ', 'org.nexaris', content)
    changes += count
    
    # Pattern 4: Update Icon= if it references nexaris  theme
    content, count = re.subn(r'nexaris [_-][a-z]', 'nexaris', content)
    changes += count
    
    if content != original_content:
        with open(filepath, 'w', encoding='utf-8') as f:
            f.write(content)
        return True
    return False

def main():
    if len(sys.argv) < 2:
        print("Usage: rename-desktop-files.py <directory>")
        sys.exit(1)
    
    target_dir = sys.argv[1]
    
    if not os.path.isdir(target_dir):
        print(f"Error: {target_dir} is not a directory")
        sys.exit(1)
    
    count = 0
    for root, dirs, files in os.walk(target_dir):
        for fname in files:
            if fname.endswith('.desktop'):
                fpath = os.path.join(root, fname)
                if rename_desktop_file(fpath):
                    count += 1
                    print(f"  Updated {fpath}")
    
    print(f"Desktop files updated: {count}")

if __name__ == '__main__':
    main()
