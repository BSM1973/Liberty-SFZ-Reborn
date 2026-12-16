#!/bin/bash
set -euo pipefail

if [[ $# != 2 ]]; then
    echo "Usage: bash packaging/test-macos.sh installer.pkg Release" >&2
    exit 2
fi
if [[ ${GITHUB_ACTIONS:-} != true || ${RUNNER_ENVIRONMENT:-} != github-hosted || $(uname -s) != Darwin ]]; then
    echo "Installation tests require a disposable GitHub-hosted macOS runner." >&2
    exit 2
fi

package=$1
release=$2
product='Liberty SFZ Reborn'
receipt=com.libertymusicsoftware.sfzreborn.installer
source_bundles=("$release/AU/$product.component" "$release/VST3/$product.vst3" "$release/Standalone/$product.app")
installed_bundles=("/Library/Audio/Plug-Ins/Components/$product.component" "/Library/Audio/Plug-Ins/VST3/$product.vst3" "/Applications/$product.app")

[[ -f "$package" ]] || { echo "Package missing: $package" >&2; exit 1; }
for bundle in "${source_bundles[@]}"; do
    [[ -d "$bundle" ]] || { echo "Build product missing: $bundle" >&2; exit 1; }
done
for bundle in "${installed_bundles[@]}" "$HOME/Library/Audio/Plug-Ins/Components/$product.component"; do
    if [[ -e "$bundle" || -L "$bundle" ]]; then
        echo "Test requires a clean runner. Existing bundle: $bundle" >&2
        exit 1
    fi
done

sudo -n /usr/sbin/installer -pkg "$package" -target /
/usr/sbin/pkgutil --pkg-info "$receipt"
for index in "${!source_bundles[@]}"; do
    source_bundle=${source_bundles[index]}
    installed_bundle=${installed_bundles[index]}
    executable=$(/usr/bin/plutil -extract CFBundleExecutable raw -o - "$source_bundle/Contents/Info.plist")
    [[ -x "$installed_bundle/Contents/MacOS/$executable" ]]
    /usr/bin/diff -qr "$source_bundle" "$installed_bundle"
    echo "Installed bundle matches the tested build: $installed_bundle"
done

app="/Applications/$product.app"
icon=$(/usr/bin/plutil -extract CFBundleIconFile raw -o - "$app/Contents/Info.plist")
[[ "$icon" == "Icon.icns" && -s "$app/Contents/Resources/$icon" ]]
python3 - "$app/Contents/Resources/$icon" <<'PYICON'
from pathlib import Path
import struct
import sys

data = Path(sys.argv[1]).read_bytes()
magic, size = struct.unpack_from(">4sI", data)
assert magic == b"icns" and size == len(data), "Invalid installed app icon"
position, types = 8, set()
while position < size:
    kind, length = struct.unpack_from(">4sI", data, position)
    assert 8 < length <= size - position, "Invalid icon representation"
    types.add(kind)
    position += length
assert b"ic10" in types, "Missing 1024-pixel icon in the installed app"
PYICON

# Wait for the user's AU registry to see the newly installed system component.
au_is_listed() {
    /usr/bin/auval -s aumu | /usr/bin/awk '$1=="aumu" && $2=="SzRb" && $3=="Lbms" {found=1} END {exit !found}'
}
if ! au_is_listed; then
    /usr/bin/killall -u "$(id -un)" AudioComponentRegistrar 2>/dev/null || true
    for attempt in 1 2 3 4 5; do
        if au_is_listed; then break; fi
        sleep 1
    done
fi
/usr/bin/auval -v aumu SzRb Lbms
