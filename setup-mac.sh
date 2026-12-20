#!/bin/bash
set -euo pipefail

if [[ "$(uname -s)" != Darwin ]]; then
    echo "This setup runs on macOS." >&2
    exit 1
fi
if [[ "$(sysctl -in sysctl.proc_translated 2>/dev/null || true)" == 1 ]]; then
    echo "Open a native Apple Silicon terminal (without Rosetta) and run this again." >&2
    exit 1
fi
if ! xcrun --find clang++ >/dev/null 2>&1; then
    xcode-select --install || true
    echo "Finish installing the Xcode Command Line Tools, then run bash setup-mac.sh again."
    exit 1
fi

if [[ "$(uname -m)" == arm64 ]]; then
    default_brew=/opt/homebrew/bin/brew
else
    default_brew=/usr/local/bin/brew
fi
if ! command -v brew >/dev/null 2>&1; then
    if [[ ! -x "$default_brew" ]]; then
        installer=$(mktemp)
        trap 'rm -f -- "$installer"' EXIT
        curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh -o "$installer"
        /bin/bash "$installer"
    fi
    eval "$("$default_brew" shellenv)"
fi

brew install allegro bullet assimp glew pkgconf
echo "Setup finished. Run ./run-mac.sh to build and start High Noon."
