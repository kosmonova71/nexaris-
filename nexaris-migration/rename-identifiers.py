#!/usr/bin/env python3
"""
Nexaris DE Migration Toolkit - Rename Identifiers
Phase 2-5: Project identity and runtime namespace renaming

This script reads the rename-map.yml and performs systematic replacement
of nexaris  identifiers with Nexaris equivalents across source files.
"""

import yaml
import sys
import os
import re
import fileinput

def load_rename_map(map_file):
    """Load the rename map from YAML file."""
    with open(map_file, 'r') as f:
        return yaml.safe_load(f)

def classify_reference(line):
    """Classify a nexaris  reference line into categories."""
    line_lower = line.lower()
    
    if 'org.nexaris ' in line_lower:
        return 'NAMESPACE'
    elif 'libnexaris ' in line_lower:
        return 'LIBRARY'
    elif 'marco' in line_lower:
        return 'WINDOWMGR'
    elif re.search(r'nexaris -([a-z]|$)', line_lower):
        return 'BRANDING'
    else:
        return 'OTHER'

def rename_in_file(filepath, rename_map, category):
    """Rename nexaris  references in a single file."""
    try:
        with open(filepath, 'r', encoding='utf-8', errors='replace') as f:
            content = f.read()
    except (IOError, OSError):
        return False
    
    changes_made = 0
    lines = content.split('\n')
    new_lines = []
    
    for line in lines:
        original_line = line
        new_line = line
        
        # Apply renames based on category
        if category == 'NAMESPACE':
            # org.nexaris  -> org.nexaris
            new_line = re.sub(r'org\.nexaris ', 'org.nexaris', new_line)
        elif category == 'LIBRARY':
            # libnexaris  -> nexaris (or keep libwnck-gtk4 as-is if GTK4)
            new_line = re.sub(r'\blibnexaris \b', 'nexaris', new_line)
        elif category == 'WINDOWMGR':
            # marco -> Wayfire (comment out or replace)
            new_line = re.sub(r'\bmarco\b', 'Wayfire', new_line)
        elif category == 'BRANDING':
            # nexaris - prefix -> nexaris-
            new_line = re.sub(r'nexaris -', 'nexaris-', new_line)
        elif category == 'OTHER':
            # Generic nexaris  -> nexaris (needs context)
            new_line = re.sub(r'\bnexaris \b', 'nexaris', new_line, count=0)
        
        if new_line != original_line:
            changes_made += 1
        new_lines.append(new_line)
    
    if changes_made > 0:
        with open(filepath, 'w', encoding='utf-8') as f:
            f.write('\n'.join(new_lines))
        return True
    return False

def main():
    if len(sys.argv) < 3:
        print("Usage: rename-identifiers.py <rename-map.yml> <file_or_directory>...")
        sys.exit(1)
    
    map_file = sys.argv[1]
    rename_map = load_rename_map(map_file)
    
    targets = sys.argv[2:]
    
    for target in targets:
        if not os.path.exists(target):
            print(f"Warning: {target} does not exist, skipping")
            continue
        
        if os.path.isfile(target):
            process_file(target, rename_map)
        elif os.path.isdir(target):
            # Walk directory tree
            for root, dirs, files in os.walk(target):
                for fname in files:
                    fpath = os.path.join(root, fname)
                    process_file(fpath, rename_map)
    
    print("Renaming complete. Review changes carefully!")

def process_file(filepath, rename_map):
    """Process a single file through all rename categories."""
    # Determine which categories apply by scanning the file
    try:
        with open(filepath, 'r', encoding='utf-8', errors='replace') as f:
            content = f.read()
    except (IOError, OSError):
        return
    
    # Apply renames for each category
    applied_any = False
    
    for category, mappings in rename_map.items():
        category_made = False
        original_content = content
        
        for old, new in mappings.items():
            if old in content:
                content = content.replace(old, new)
                category_made = True
        
        if category_made:
            applied_any = True
            # Write the modified content
            with open(filepath, 'w', encoding='utf-8') as f:
                f.write(content)
            print(f"  Modified {filepath} (category: {category})")
    
    return applied_any

if __name__ == '__main__':
    main()
