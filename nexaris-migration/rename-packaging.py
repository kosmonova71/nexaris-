#!/usr/bin/env python3
"""
Nexaris DE Migration Toolkit - Packaging Renaming
Phase 8: Fedora packaging

Handles RPM spec file renaming and package name changes
from nexaris -* to nexaris-*.
"""

import re
import sys
import os

def rename_rpm_spec(filepath):
    """Rename an RPM spec file from nexaris  to Nexaris."""
    try:
        with open(filepath, 'r', encoding='utf-8', errors='replace') as f:
            content = f.read()
    except (IOError, OSError):
        return False
    
    changes = 0
    original = content
    
    # Pattern 1: Package name
    content, count = re.subn(r'^Name: nexaris -', 'Name: nexaris-', content, flags=re.MULTILINE)
    changes += count
    
    # Pattern 2: Summary/Description
    content, count = re.subn(r'^Summary: .*nexaris ', 'Summary: Nexaris', content, flags=re.MULTILINE)
    changes += count
    
    # Pattern 3: BuildRequires for nexaris  packages
    content, count = re.subn(r'BuildRequires: nexaris -', 'BuildRequires: nexaris-', content, flags=re.MULTILINE)
    changes += count
    
    # Pattern 4: Requires for nexaris  packages
    content, count = re.subn(r'Requires: nexaris -', 'Requires: nexaris-', content, flags=re.MULTILINE)
    changes += count
    
    # Pattern 5: Provides/Obsoletes
    content, count = re.subn(r'Obsoletes: nexaris -', 'Obsoletes: nexaris-', content, flags=re.MULTILINE)
    changes += count
    
    # Pattern 6: %package subsections
    content, count = re.subn(r'%package nexaris ', '%package nexaris', content, flags=re.MULTILINE)
    changes += count
    
    if content != original:
        with open(filepath, 'w', encoding='utf-8') as f:
            f.write(content)
        return True
    return False

def main():
    if len(sys.argv) < 2:
        print("Usage: rename-packaging.py <directory containing .spec files>")
        sys.exit(1)
    
    target_dir = sys.argv[1]
    
    if not os.path.isdir(target_dir):
        print(f"Error: {target_dir} is not a directory")
        sys.exit(1)
    
    count = 0
    for root, dirs, files in os.walk(target_dir):
        for fname in files:
            if fname.endswith('.spec'):
                fpath = os.path.join(root, fname)
                if rename_rpm_spec(fpath):
                    count += 1
                    print(f"  Updated {fpath}")
    
    print(f"RPM spec files updated: {count}")

if __name__ == '__main__':
    main()
