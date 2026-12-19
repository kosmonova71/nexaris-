#!/bin/bash
# Nexaris DE Migration Toolkit - Backup
# Phase 0/10: Backup before renaming operations

set -e

echo "=== Nexaris DE Migration Toolkit ==="
echo "Phase 0: Create backups before renaming"
echo ""

BACKUP_DIR="nexaris-migration-backup-$(date +%Y%m%d-%H%M%S)"
nexaris _ROOT="/home/shadowyfigure/nexaris "

echo "Creating backup at: $BACKUP_DIR"
echo ""

# Create tar.gz backup of the entire nexaris  source tree
cd "$nexaris _ROOT"
tar czf "../$BACKUP_DIR.tar.gz" \
    --exclude=".git" \
    --exclude="stage" \
    --exclude="*.tmp" \
    --exclude="audit-results" \
    --exclude="*.log" \
    .

BACKUP_SIZE=$(du -sh "../$BACKUP_DIR.tar.gz" | cut -f1)
echo "Backup created: ../$BACKUP_DIR.tar.gz ($BACKUP_SIZE)"
echo ""

# Also backup the migration toolkit itself
cd /home/shadowyfigure/nexaris 
tar czf "$BACKUP_DIR-toolkit.tar.gz" nexaris-migration/
echo "Toolkit backup: $BACKUP_DIR-toolkit.tar.gz"
echo ""

echo "Backup complete. To restore:"
echo "  tar xzf ../$BACKUP_DIR.tar.gz"
echo "  (This will restore the original nexaris  source tree)"
echo ""
echo "Backup contents overview:"
tar tzf "../$BACKUP_DIR.tar.gz" | head -20
