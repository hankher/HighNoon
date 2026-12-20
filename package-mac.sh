#!/bin/bash
set -euo pipefail

cd -- "$(dirname -- "$0")"
arch="$(uname -m)"
if [[ "$(uname -s)" != Darwin || ( "$arch" != arm64 && "$arch" != x86_64 ) ]]; then
    echo "Build the package on a native Apple Silicon or Intel Mac." >&2
    exit 1
fi

output="$PWD/build/macos-packages"
mkdir -p "$output"
staging="$(mktemp -d "$output/stage.XXXXXXXX")"
trap 'rm -rf -- "$staging"' EXIT
app="$staging/High Noon.app"
contents="$app/Contents"
game="$contents/MacOS/HighNoon"
libraries="$contents/Frameworks"
resources="$contents/Resources"
archive="$output/HighNoon-macOS-$arch.zip"

mkdir -p "$contents/MacOS" "$resources/third_party"
install -m 755 HighNoon "$game"
ditto assets "$resources/assets"
ditto third_party/licenses "$resources/third_party/licenses"
ditto third_party/notices "$resources/third_party/notices"
cat > "$contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleDevelopmentRegion</key><string>zh-TW</string>
    <key>CFBundleExecutable</key><string>HighNoon</string>
    <key>CFBundleIdentifier</key><string>com.hankher.highnoon</string>
    <key>CFBundleName</key><string>High Noon</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>0.29.1</string>
    <key>CFBundleVersion</key><string>0.29.1</string>
    <key>LSMinimumSystemVersion</key><string>15.0</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST
plutil -lint "$contents/Info.plist"

# Rewrite every third-party dependency to run from inside the app bundle.
dylibbundler -b -cd -ns -x "$game" -d "$libraries" \
    -p '@executable_path/../Frameworks/' -s "$(brew --prefix)/lib" <<< quit

formulae="$(brew deps --union allegro bullet assimp glew)"
while IFS= read -r formula; do
    prefix="$(brew --prefix "$formula")"
    notices="$resources/third_party/licenses/homebrew/${formula##*/}"
    for file in "$prefix"/{LICENSE,COPYING,COPYRIGHT,NOTICE,License,Copyright,license}*; do
        [[ -f "$file" ]] || continue
        mkdir -p "$notices"
        cp -L "$file" "$notices/"
    done
done < <(printf '%s\n' allegro assimp bullet glew "$formulae" | sort -u)

for object in "$game" "$libraries"/*.dylib; do
    [[ -L "$object" ]] && continue
    lipo "$object" -verify_arch "$arch"

    loads="$(otool -arch "$arch" -L "$object")"
    while IFS= read -r library; do
        case "$library" in
            /usr/lib/*|/System/Library/*) ;;
            '@executable_path/../Frameworks/'*)
                test -f "$libraries/${library##*/}"
                ;;
            *)
                echo "Unbundled dependency in $object: $library" >&2
                exit 1
                ;;
        esac
    done < <(printf '%s\n' "$loads" | sed -E '1d; s/^[[:space:]]*//; s/ \(compatibility version.*$//')

    # The rewritten imports use explicit paths. Remove old search paths,
    # including duplicates produced when the bundler rewrites distinct paths.
    commands="$(otool -arch "$arch" -l "$object")"
    while IFS= read -r rpath; do
        install_name_tool -delete_rpath "$rpath" "$object"
    done < <(printf '%s\n' "$commands" | awk '
        $1 == "cmd" { in_rpath = ($2 == "LC_RPATH") }
        in_rpath && $1 == "path" {
            sub(/^[[:space:]]*path /, "")
            sub(/ \(offset [0-9]+\)$/, "")
            print
        }
    ')

    if [[ "$object" != "$game" ]]; then
        codesign --force --sign - "$object"
    fi
done

codesign --force --sign - "$app"
codesign --verify --deep --strict "$app"
stagedArchive="$staging/HighNoon.zip"
ditto -c -k --keepParent "$app" "$stagedArchive"
mkdir "$staging/relocated"
ditto -x -k "$stagedArchive" "$staging/relocated"
codesign --verify --deep --strict "$staging/relocated/High Noon.app"
test -f "$staging/relocated/High Noon.app/Contents/Resources/assets/town.png"
mv -f "$stagedArchive" "$archive"
echo "$archive"
