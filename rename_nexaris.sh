#!/bin/bash
set -euo pipefail

MATE_DIR="/home/shadowyfigure/MATE"

echo "=== Renaming Mate to Nexaris ==="

# Directory rename map: old_name -> new_name
declare -A RENAME_DIRS=(
    ["libmateweather-gtk4"]="nexaris-weather-gtk4"
    ["libmatekbd-gtk4"]="nexaris-kbd-gtk4"
    ["mate-menus"]="nexaris-menus"
    ["caja-master"]="nexaris-master"
    ["caja-extensions-master"]="nexaris-extensions-master"
    ["mate-polkit-master"]="nexaris-polkit-master"
    ["mate-notification-daemon-master"]="nexaris-notification-daemon-master"
)

# Rename directories
for old_name in "${!RENAME_DIRS[@]}"; do
    new_name="${RENAME_DIRS[$old_name]}"
    old_path="${MATE_DIR}/${old_name}"
    new_path="${MATE_DIR}/${new_name}"
    
    if [ ! -d "$old_path" ]; then
        echo "SKIP: ${old_name} not found"
        continue
    fi
    
    if [ -d "$new_path" ]; then
        echo "SKIP: ${new_name} already exists, skipping ${old_name}"
        continue
    fi
    
    echo "Renaming: ${old_name} -> ${new_name}"
    mv "$old_path" "$new_path"
    echo "  DONE"
done

echo "=== Directory renaming complete ==="

# Update meson.build project names
echo "Updating meson.build project names..."

# List of directories and their old/new project names
PROJECT_UPDATES=(
    "nexaris-weather-gtk4:libmateweather-gtk4"
    "nexaris-kbd-gtk4:libmatekbd-gtk4"
    "nexaris-menus:mate-menus"
    "nexaris-master:caja-master"
    "nexaris-extensions-master:caja-extensions-master"
    "nexaris-polkit-master:mate-polkit-master"
    "nexaris-notification-daemon-master:mate-notification-daemon-master"
)

for proj_update in "${PROJECT_UPDATES[@]}"; do
    dir_name="${proj_update%%:*}"
    old_proj="${proj_update##*:}"
    new_proj="${old_proj/mate/nexaris}"
    
    dir_path="${MATE_DIR}/${dir_name}"
    if [ ! -d "$dir_path" ]; then
        echo "SKIP: ${dir_name} not found"
        continue
    fi
    
    meson_file="${dir_path}/meson.build"
    if [ ! -f "$meson_file" ]; then
        echo "SKIP: meson.build not found in ${dir_name}"
        continue
    fi
    
    echo "Updating: ${dir_name} - ${old_proj} -> ${new_proj}"
    
    # Read and update meson.build
    temp_file=$(mktemp)
    while IFS= read -r line; do
        if echo "$line" | grep -q "^project("; then
            # Replace the project name
            new_line=$(echo "$line" | sed "s/${old_proj}/${new_proj}/g")
            echo "$new_line" > "$temp_file"
            cat "$temp_file"
        else
            echo "$line"
        fi
    done < "$meson_file" > "${meson_file}.new"
    mv "${meson_file}.new" "$meson_file"
    rm -f "$temp_file"
done

echo "=== Meson.build updates complete ==="

# Update file contents: replace "Mate" with "Nexaris" 
echo "Updating file contents..."

# Common patterns to replace in C source/header files
find . -type f \( -name "*.c" -o -name "*.h" -o -name "*.md" -o -name "*.xml" -o -name "*.in" \) | while read -r fpath; do
    # Skip .git directory
    echo "$fpath" | grep -q '\.git' && continue
    
    # Replace MATE with Nexaris (case sensitive)
    # Also replace mate_ with nexaris_
    # Also replace mate- with nexaris-
    
    # Create temp file for modified content
    tmp=$(mktemp)
    
    # Read file and replace
    content=$(cat "$fpath")
    
    # Replace MATE with Nexaris (but not in words like "mate" that are part of other words)
    # Only replace standalone "MATE" or "Mate" 
    new_content=$(echo "$content" | \
        sed 's/\bMATE\b/Nexaris/g' | \
        sed 's/\bmate\b/nexaris/g')
    
    if [ "$new_content" != "$content" ]; then
        echo "$new_content" > "$fpath"
        echo "  Updated: $(basename "$fpath")"
    fi
    
    rm -f "$tmp"
done

echo "=== File content updates complete ==="

echo "=== All renaming complete ==="