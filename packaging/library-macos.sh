#!/bin/bash
set -euo pipefail

if [[ $# -lt 2 || $# -gt 3 || ( $# -eq 3 && $3 != --test-install ) ]]; then
    echo "Usage: bash packaging/library-macos.sh <pack directory> <output directory> [--test-install]" >&2
    exit 2
fi
pack=$1
output=$2
tools_dir=$(dirname "$0")
work=$(mktemp -d "${TMPDIR:-/tmp}/liberty-library.XXXXXX")
trap 'rm -rf "$work"' EXIT
if [[ ${3:-} == --test-install ]]; then
    if [[ ${GITHUB_ACTIONS:-} != true || ${RUNNER_ENVIRONMENT:-} != github-hosted || $(uname -s) != Darwin ]]; then
        echo "Test installation requires a disposable GitHub-hosted Mac." >&2
        exit 2
    fi
    # Exercise the publisher's private umask and common Finder transfer files.
    mkdir "$work/private"
    cp -R "$pack" "$work/private/"
    pack="$work/private/$(basename "$pack")"
    touch "$pack/.DS_Store" "$pack/Content/._finder-transfer"
    find "$pack" -type d -exec chmod 0700 {} +
    find "$pack" -type f -exec chmod 0600 {} +
fi
payload="$work/payload"
metadata=$(python3 "$tools_dir/library_payload.py" "$pack" --stage "$payload")
id=$(python3 -c 'import json,sys; print(json.load(sys.stdin)["id"])' <<< "$metadata")
version=$(python3 -c 'import json,sys; print(json.load(sys.stdin)["version"])' <<< "$metadata")
location="/Library/Application Support/Liberty Music Software/Liberty SFZ Reborn/Libraries/$id"
receipt="com.libertymusicsoftware.sfzreborn.library.$id"
file="Liberty-SFZ-Reborn-$id-$version-macOS.pkg"
mkdir -p "$output"

# Scope the entire receipt to one library. The postinstall only repairs the
# permissions of the Reborn catalogue and its root-owned pack directories.
/usr/bin/pkgbuild --root "$payload" --install-location "$location" --identifier "$receipt" \
    --version "$version" --ownership recommended --scripts "$tools_dir/library-access" "$work/$file"
/usr/sbin/pkgutil --expand-full "$work/$file" "$work/expanded"
/usr/bin/diff -qr "$payload" "$work/expanded/Payload"
mv -f "$work/$file" "$output/$file"
echo "Built $output/$file"

if [[ ${3:-} == --test-install ]]; then
    if [[ -e "$location" || -L "$location" ]]; then
        echo "Test requires a clean library destination: $location" >&2
        exit 1
    fi
    sudo -n /usr/sbin/installer -pkg "$output/$file" -target /
    /usr/sbin/pkgutil --pkg-info "$receipt"
    /usr/bin/diff -qr "$payload" "$location"
    python3 - "$location" "$pack" <<'PYTEST'
from pathlib import Path
import stat
import sys
installed, private = map(Path, sys.argv[1:])
for path in [installed, *installed.rglob("*")]:
    mode = stat.S_IMODE(path.stat().st_mode)
    public = 5 if path.is_dir() else 4
    if mode & public != public:
        sys.exit(f"Unusable access mode for customers: {mode:o} {path}")
if stat.S_IMODE((private / "manifest.json").stat().st_mode) != 0o600 or not (private / ".DS_Store").exists():
    sys.exit("Installer changed the publisher's private source")
PYTEST
    echo "Library installed, verified and accessible to all local DAW users: $location"
fi
