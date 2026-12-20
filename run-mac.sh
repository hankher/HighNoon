#!/bin/bash
set -euo pipefail

if [[ "$(uname -s)" != Darwin ]]; then
    echo "This launcher runs on macOS." >&2
    exit 1
fi
if [[ "$(sysctl -in sysctl.proc_translated 2>/dev/null || true)" == 1 ]]; then
    echo "Use a native Apple Silicon terminal (without Rosetta)." >&2
    exit 1
fi
if ! command -v brew >/dev/null 2>&1; then
    if [[ "$(uname -m)" == arm64 ]]; then
        brew_path=/opt/homebrew/bin/brew
    else
        brew_path=/usr/local/bin/brew
    fi
    if [[ ! -x "$brew_path" ]]; then
        echo "Run bash setup-mac.sh first." >&2
        exit 1
    fi
    eval "$("$brew_path" shellenv)"
fi

cd -- "$(dirname -- "$0")"
exec make run
