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

/usr/bin/plutil -lint "$contents/Info.plist"
# Bundle verified arm64 binaries so the author installs no developer tools.
mkdir -p "$stage/tools" "$contents/Resources/Licenses" "$contents/Resources/LibraryAccessScripts"
install -m 755 "$here/../library-access/postinstall" "$contents/Resources/LibraryAccessScripts/postinstall"
curl --fail --location --silent --show-error --retry 3 --proto '=https' --proto-redir '=https' \
    https://github.com/cli/cli/releases/download/v2.83.0/gh_2.83.0_macOS_arm64.zip -o "$stage/tools/gh.zip"
echo "fecba907bc361d5e33620dbf1145f11432c39fb2b388a839463cfbb89a84820b  $stage/tools/gh.zip" | shasum -a 256 -c -
/usr/bin/ditto -x -k "$stage/tools/gh.zip" "$stage/tools/gh"
install -m 755 "$stage/tools/gh/gh_2.83.0_macOS_arm64/bin/gh" "$contents/Helpers/gh"
curl --fail --location --silent --show-error --retry 3 --proto '=https' --proto-redir '=https' \
    https://github.com/FiloSottile/age/releases/download/v1.3.1/age-v1.3.1-darwin-arm64.tar.gz -o "$stage/tools/age.tar.gz"
echo "01120ea2cbf0463d4c6bd767f99f3271bbed1cdc8a9aa718a76ba1fe4f01998b  $stage/tools/age.tar.gz" | shasum -a 256 -c -
/usr/bin/tar -xzf "$stage/tools/age.tar.gz" -C "$stage/tools"
install -m 755 "$stage/tools/age/age" "$contents/Helpers/age"
install -m 755 "$stage/tools/age/age-keygen" "$contents/Helpers/age-keygen"
cp "$here/licenses/gh.txt" "$contents/Resources/Licenses/gh.txt"
cp "$here/licenses/age.txt" "$contents/Resources/Licenses/age.txt"
for helper in gh age age-keygen; do
    /usr/bin/lipo -archs "$contents/Helpers/$helper" | grep -qw arm64
    /usr/bin/codesign --force --sign - --options runtime "$contents/Helpers/$helper"
done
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
