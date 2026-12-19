#!/usr/bin/env python3
"""
Nexaris DE Migration Toolkit - Build System Renaming
Phase 3-4: Build-system renaming

Handles Meson build files, Autotools (Makefile.am), and other build infrastructure
renaming from nexaris  to Nexaris identifiers.
"""

import re
import sys
import os

def rename_meson_build(filepath):
    """Rename Meson build file from nexaris  to Nexaris."""
    try:
        with open(filepath, 'r', encoding='utf-8', errors='replace') as f:
            content = f.read()
    except (IOError, OSError):
        return False
    
    changes = 0
    original = content
    
    # Pattern 1: Project name.  Meson only allows single-quoted strings;
    # rename 'nexaris ...' -> 'nexaris...' in place, preserving the quote
    # style.  (The previous version inserted project("nexaris after
    # every project( call, corrupting meson.build files.)
    content, count = re.subn(
        r"project\((\s*)(['\"])([^'\"]+)(['\"])",
        lambda m: "project({}{}{}{}".format(
            m.group(1), m.group(2),
            m.group(3).replace('nexaris ', 'nexaris'), m.group(4)),
        content)
    changes += count

    # Pattern 2: Package version (single-quoted in meson.build)
    content, count = re.subn(r"VERSION\s*=\s*'[^']*'", "VERSION = '1.0.0'", content)
    changes += count

    # Pattern 3: Dependencies
    content, count = re.subn(
        r"dependency\((['\"])nexaris -",
        lambda m: "dependency({}nexaris-".format(m.group(1)),
        content)
    changes += count
    
    # Pattern 4: Include directories
    content, count = re.subn(r'includedir.*nexaris ', 'includedir nexaris', content)
    changes += count
    
    if content != original:
        with open(filepath, 'w', encoding='utf-8') as f:
            f.write(content)
        return True
    return False

def rename_autotools(filepath):
    """Rename Autotools Makefile.am from nexaris  to Nexaris."""
    try:
        with open(filepath, 'r', encoding='utf-8', errors='replace') as f:
            content = f.read()
    except (IOError, OSError):
        return False
    
    changes = 0
    original = content
    
    # Pattern 1: Package name
    content, count = re.subn(r'^NAME\s*=\s*nexaris -', 'NAME = nexaris-', content, flags=re.MULTILINE)
    changes += count
    
    # Pattern 2: Source files referencing nexaris 
    # NOTE: the replacement must be a raw string; 'nexaris_\1' as a
    # plain string is "nexaris_" + chr(1), which destroyed variable
    # names (nexaris_<0x01>) when this script was run tree-wide.
    content, count = re.subn(r'nexaris _([a-z_]+)', r'nexaris_\1', content)
    changes += count
    
    # Pattern 3: CFLAGS/LDFLAGS referencing nexaris 
    content, count = re.subn(r'-lnexaris ', '-lnexaris', content)
    changes += count
    
    # Pattern 4: Prefix configuration
    content, count = re.subn(r'--with-nexaris ', '--with-nexaris', content)
    changes += count
    
    if content != original:
        with open(filepath, 'w', encoding='utf-8') as f:
            f.write(content)
        return True
    return False

def main():
    if len(sys.argv) < 2:
        print("Usage: rename-build-files.py <file_or_directory>")
        sys.exit(1)
    
    target = sys.argv[1]
    
    if not os.path.exists(target):
        print(f"Error: {target} does not exist")
        sys.exit(1)
    
    if os.path.isfile(target):
        # Determine file type and rename accordingly
        if target.endswith('meson.build'):
            if rename_meson_build(target):
                print(f"  Updated Meson build: {target}")
        elif target.endswith('.am') or target.endswith('Makefile.am'):
            if rename_autotools(target):
                print(f"  Updated Autotools: {target}")
        else:
            # Try both
            renamed = rename_meson_build(target) or rename_autotools(target)
            if renamed:
                print(f"  Updated build file: {target}")
    elif os.path.isdir(target):
        count = 0
        for root, dirs, files in os.walk(target):
            for fname in files:
                fpath = os.path.join(root, fname)
                if fname.endswith('meson.build') or fname.endswith('.am') or fname.endswith('Makefile.am'):
                    renamed = rename_meson_build(fpath) or rename_autotools(fpath)
                    if renamed:
                        count += 1
                        print(f"  Updated: {fpath}")
        print(f"Build files updated: {count}")

if __name__ == '__main__':
    main()
