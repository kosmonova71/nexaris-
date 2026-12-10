#!/bin/bash
# Nexaris DE Migration Toolkit - Audit MATE References
# Phase 9: Complete independence audit

set -e

MATE_ROOT="/home/shadowyfigure/MATE"
AUDIT_DIR="audit-results"
SEARCH_PATTERN='mate|org\.mate|libmate|marco'

echo "=== Nexaris DE Migration Toolkit ==="
echo "Phase 9: Complete independence audit"
echo ""
echo "Searching for remaining MATE references..."
echo ""

# Create audit directory
rm -rf "$AUDIT_DIR"
mkdir -p "$AUDIT_DIR"

# Track findings
TOTAL_MATE=0
FILE_COUNT=0

# Search in source files (exclude images, svgs)
echo "Searching source files for MATE references..."
find "$MATE_ROOT" -type f \( -name "*.c" -o -name "*.h" -o -name "*.py" -o -name "*.vala" -o -name "*.gs" -o -name "*.mm" -o -name "*.hpp" -o -name "*.cpp" -o -name "Makefile.am" -o -name "CMakeLists.txt" -o -name "meson.build" \) 2>/dev/null | while read -r file; do
    FILE_COUNT=$((FILE_COUNT + 1))
    
    # Get relative path
    rel_path="${file#$MATE_ROOT/}"
    
    # Search for MATE references
    matches=$(grep -n -iE 'mate|org\.mate|libmate|marco' "$file" 2>/dev/null || true)
    
    if [ -n "$matches" ]; then
        TOTAL_MATE=$((TOTAL_MATE + 1))
        echo "FOUND: $rel_path" >> "$AUDIT_DIR/mate-references.txt"
        echo "$matches" >> "$AUDIT_DIR/mate-references.txt"
        echo "---" >> "$AUDIT_DIR/mate-references.txt"
    fi
done

echo ""
echo "=== Audit Summary ==="
echo "Total source files examined: $FILE_COUNT"
echo "Files with MATE references: $TOTAL_MATE"
echo ""
echo "Audit results in: $AUDIT_DIR/mate-references.txt"
echo ""
echo "If $TOTAL_MATE = 0, Nexaris DE is fully independent!"
echo "If $TOTAL_MATE > 0, review the references and decide which to keep/replace."
echo ""
echo "Categories of references to check:"
echo "  1. Branding: mate- project names, MATE logos, trademarks -> Replace"
echo "  2. Internal IDs: org.mate namespaces, D-Bus services -> Replace"
echo "  3. Libraries: libmate -> Check if GTK4 fork needed -> Replace or keep"
echo "  4. Window manager: marco -> Already retired (use Wayfire) -> Remove"
echo "  5. Historical: Copyright notices, attribution -> Keep as-is"
