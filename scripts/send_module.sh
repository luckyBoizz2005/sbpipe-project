#!/usr/bin/env bash
set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"

scp -P 2222 "$PROJECT_DIR/driver/sbpipe.ko" \
    student@127.0.0.1:/home/student/
