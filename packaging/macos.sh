#!/bin/bash
set -euo pipefail

if [[ $# -ne 3 ]]; then
    echo "Usage: $0 <Release artefacts directory> <version> <output directory>" >&2
    exit 2
fi
release=$1
version=$2
output=$3
tools_dir=$(dirname "$0")
if [[ ! $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "Expected a numeric major.minor.patch version, got '$version'" >&2
    exit 2
fi

work=$(mktemp -d "${TMPDIR:-/tmp}/liberty-sfz-pkg.XXXXXX")
trap 'rm -rf "$work"' EXIT
root="$work/root"
mkdir -p "$root" "$output"
name='Liberty SFZ Reborn'
receipt='com.libertymusicsoftware.sfzreborn.installer'
installer="Liberty-SFZ-Reborn-$version-macOS.pkg"
sources=("AU/$name.component" "VST3/$name.vst3" "Standalone/$name.app")
destinations=("Library/Audio/Plug-Ins/Components/$name.component" "Library/Audio/Plug-Ins/VST3/$name.vst3" "Applications/$name.app")

for i in "${!sources[@]}"; do
    source_bundle="$release/${sources[i]}"
    info="$source_bundle/Contents/Info.plist"
    actual_version=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$info")
    executable=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' "$info")
    if [[ $actual_version != "$version" || ! -x "$source_bundle/Contents/MacOS/$executable" ]]; then
        echo "Unexpected bundle version or missing executable in $source_bundle" >&2
        exit 1
    fi
    destination="$root/${destinations[i]}"
    mkdir -p "$(dirname "$destination")"
    /usr/bin/ditto "$source_bundle" "$destination"
done

# Installer must target the system plug-in directories, even if a DAW or a
# build directory contains another copy with the same bundle identifier.
python3 - "$work/components.plist" "${destinations[@]}" <<'PY'
import plistlib
import sys

components = [
    dict(RootRelativeBundlePath=path, BundleIsRelocatable=False,
         BundleIsVersionChecked=True, BundleHasStrictIdentifier=True,
         BundleOverwriteAction="upgrade")
    for path in sys.argv[2:]
]
with open(sys.argv[1], "wb") as stream:
    plistlib.dump(components, stream)
PY

/usr/bin/pkgbuild --root "$root" --install-location / --identifier "$receipt" \
    --version "$version" --ownership recommended --component-plist "$work/components.plist" \
    --scripts "$tools_dir/library-access" \
    "$work/$installer"

/usr/sbin/pkgutil --expand-full "$work/$installer" "$work/expanded"
/usr/bin/diff -qr "$root" "$work/expanded/Payload"
python3 - "$work/expanded/PackageInfo" "$receipt" "$version" <<'PY'
import sys
import xml.etree.ElementTree as ET

info = ET.parse(sys.argv[1]).getroot()
if (info.get("identifier"), info.get("version"), info.get("install-location")) != (sys.argv[2], sys.argv[3], "/"):
    sys.exit("Unexpected installation receipt or destination in PackageInfo")
PY

mv -f "$work/$installer" "$output/$installer"
echo "Verified $output/$installer"
