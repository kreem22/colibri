#!/bin/sh
# Verify an M5A bundle from an isolated committed-tree extraction.
set -eu
[ "$#" -eq 1 ] || { echo "usage: $0 EVIDENCE_DIR" >&2; exit 2; }
EVIDENCE=$1
[ -f "$EVIDENCE/source-sha256.txt" ]
[ -f "$EVIDENCE/SHA256SUMS" ]
shasum -a 256 -c "$EVIDENCE/source-sha256.txt"
(
    cd "$EVIDENCE"
    shasum -a 256 -c SHA256SUMS
)
