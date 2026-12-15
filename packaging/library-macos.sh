#!/bin/bash
set -euo pipefail

if [[ $# -lt 2 || $# -gt 3 || ( $# -eq 3 && $3 != --test-install ) ]]; then
    echo "Usage: bash packaging/library-macos.sh <pack directory> <output directory> [--test-install]" >&2
    exit 2
fi
pack=$1
output=$2
tools_dir=$(dirname "$0")
metadata=$(python3 "$tools_dir/library_payload.py" "$pack")
id=$(python3 -c 'import json,sys; print(json.load(sys.stdin)["id"])' <<< "$metadata")
version=$(python3 -c 'import json,sys; print(json.load(sys.stdin)["version"])' <<< "$metadata")
location="/Library/Application Support/Liberty Music Software/Liberty SFZ Reborn/Libraries/$id"
receipt="com.libertymusicsoftware.sfzreborn.library.$id"
file="Liberty-SFZ-Reborn-$id-$version-macOS.pkg"
work=$(mktemp -d "${TMPDIR:-/tmp}/liberty-library.XXXXXX")
trap 'rm -rf "$work"' EXIT
mkdir -p "$output"

# Scope the entire receipt to one library. Paths are data only; the package
# does not run installation scripts or register an application or audio unit.
/usr/bin/pkgbuild --root "$pack" --install-location "$location" --identifier "$receipt" \
    --version "$version" --ownership recommended "$work/$file"
/usr/sbin/pkgutil --expand-full "$work/$file" "$work/expanded"
/usr/bin/diff -qr "$pack" "$work/expanded/Payload"
mv -f "$work/$file" "$output/$file"
echo "Built $output/$file"

if [[ ${3:-} == --test-install ]]; then
    if [[ ${GITHUB_ACTIONS:-} != true || ${RUNNER_ENVIRONMENT:-} != github-hosted || $(uname -s) != Darwin ]]; then
        echo "Test installation requires a disposable GitHub-hosted Mac." >&2
        exit 2
    fi
    if [[ -e "$location" || -L "$location" ]]; then
        echo "Test requires a clean library destination: $location" >&2
        exit 1
    fi
    sudo -n /usr/sbin/installer -pkg "$output/$file" -target /
    /usr/sbin/pkgutil --pkg-info "$receipt"
    /usr/bin/diff -qr "$pack" "$location"
    echo "Library installed and verified: $location"
fi
