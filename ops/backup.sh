#!/usr/bin/env bash
set -euo pipefail

APP_DIR="${APP_DIR:-/opt/xtatech-lora-bridge}"
BACKUP_DIR="${BACKUP_DIR:-$HOME/xtatech-lora-backups}"
mkdir -p "$BACKUP_DIR"
chmod 700 "$BACKUP_DIR"

STAMP="$(date -u +%Y%m%dT%H%M%SZ)"
ARCHIVE="$BACKUP_DIR/xtatech-lora-bridge-$STAMP.tar.gz"
tar -czf "$ARCHIVE" -C "$APP_DIR" config.yaml certs .installed_commit
chmod 600 "$ARCHIVE"
find "$BACKUP_DIR" -maxdepth 1 -type f -name 'xtatech-lora-bridge-*.tar.gz' -mtime +30 -delete
echo "Backup written: $ARCHIVE"
