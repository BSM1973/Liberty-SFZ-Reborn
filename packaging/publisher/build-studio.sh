#!/bin/bash
set -euo pipefail

inspector=${1:?Indiquez le chemin de RebornInspectFactory}
out=${2:?Indiquez le dossier de compilation}
here=$(cd "$(dirname "$0")" && pwd)
[[ -x "$inspector" ]]
mkdir -p "$out"
out=$(cd "$out" && pwd)
stage=$(mktemp -d "$out/.studio.XXXXXXXX")
trap 'rm -rf "$stage"' EXIT
app="$stage/Liberty Library Studio.app"
contents="$app/Contents"
mkdir -p "$contents/MacOS" "$contents/Resources" "$contents/Helpers"

install -m 755 "$inspector" "$contents/Helpers/RebornInspectFactory"
cp "$here/Studio-Info.plist" "$contents/Info.plist"
# Shared local Apple workflow, vendored from Liberty Release Center 590f09f.
cp "$here/notarize-library-local.sh" "$contents/Resources/notarize-library-local.sh"
cp "$here/../library-windows.iss" "$contents/Resources/library-windows.iss"
/usr/bin/plutil -lint "$contents/Info.plist"
xcrun swiftc -swift-version 5 -parse-as-library -O -target arm64-apple-macos15.0 \
    -framework SwiftUI -framework AppKit -framework CryptoKit "$here"/gui/*.swift \
    -o "$contents/MacOS/LibertyLibraryStudio"

xcrun swift "$here/branding/make-icon.swift" "$stage/studio.png"
iconset="$stage/Studio.iconset"
mkdir -p "$iconset"
for size in 16 32 128 256 512; do
    /usr/bin/sips -z "$size" "$size" "$stage/studio.png" --out "$iconset/icon_${size}x${size}.png" >/dev/null
    double=$((size * 2))
    /usr/bin/sips -z "$double" "$double" "$stage/studio.png" --out "$iconset/icon_${size}x${size}@2x.png" >/dev/null
done
/usr/bin/iconutil -c icns "$iconset" -o "$contents/Resources/Studio.icns"
/usr/bin/codesign --force --sign - --options runtime "$contents/Helpers/RebornInspectFactory"
/usr/bin/codesign --force --sign - --options runtime "$app"
/usr/bin/codesign --verify --deep --strict --verbose=2 "$app"
/usr/bin/ditto -c -k --norsrc --keepParent "$app" "$stage/Liberty-Library-Studio-Mac.zip"
/usr/bin/ditto "$app" "$out/Liberty Library Studio.app"
mv "$stage/Liberty-Library-Studio-Mac.zip" "$out/Liberty-Library-Studio-Mac.zip"
