#!/bin/bash
set -euo pipefail

app=${1:?Supply the path to the built macOS .app}
root=$(cd "$(dirname "$0")/../../.." && pwd)
app=$(cd "$app" && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/liberty-studio.XXXXXXXX")
work=$(cd "$work" && pwd -P)
trap 'rm -rf "$work"' EXIT
source_dir="$work/Sources privées"
mkdir -p "$work/Keys" "$work/Livraisons" "$source_dir/Pianos/Mapping" "$source_dir/Prises"
chmod 0700 "$work/Keys"
cp "$root/Examples/Soft.wav" "$source_dir/Prises/Prise douce.wav"
cp "$root/Examples/GlassKeys.sfz" "$source_dir/Essai.sfz"
printf '%s\n' '#include "Mapping/notes.inc"' > "$source_dir/Pianos/Étude.sfz"
printf '%s\n' '<region> key=60 sample=../Prises/Prise douce.wav' > "$source_dir/Pianos/Mapping/notes.inc"
ln -s "$root/Examples/GlassKeys.sfz" "$source_dir/Lien exclu.sfz"
printf '%s\n' 'fichier privé hors de la librairie' > "$source_dir/notes.txt"

# Reproduce the private key format of the previous .command with a disposable password.
(umask 077
    printf '%s\n' 'essai éditeur' | /usr/bin/openssl genrsa -aes256 -passout stdin -out "$work/Keys/PublisherPrivateKey.pem" 3072
    printf '%s\n' 'essai éditeur' | /usr/bin/openssl rsa -in "$work/Keys/PublisherPrivateKey.pem" -passin stdin -pubout -out "$work/Keys/PublisherPublicKey.pem"
)

sources=()
for file in "$root"/packaging/publisher/gui/*.swift; do
    [[ $(basename "$file") == PublisherApp.swift ]] || sources+=("$file")
done
xcrun swiftc -swift-version 5 -parse-as-library -target "$(uname -m)-apple-macos15.0" \
    "${sources[@]}" "$root/packaging/publisher/gui-tests/StudioIntegration.swift" -o "$work/StudioIntegration"
"$work/StudioIntegration" "$app" "$work"
pack=$(cat "$work/pack-path")
installer=$(cat "$work/installer-path")
/usr/bin/openssl dgst -sha256 -verify "$work/Clé à transmettre.pem" -signature "$pack/manifest.sig" "$pack/manifest.json"
/usr/sbin/pkgutil --expand-full "$installer" "$work/expanded"
/usr/bin/diff -qr "$pack" "$work/expanded/Payload"
python3 - "$pack" "$source_dir" "$work/expanded" <<'PY'
import hashlib
import json
from pathlib import Path
import stat
import sys
import unicodedata
import xml.etree.ElementTree as ET
pack, source, expanded = map(Path, sys.argv[1:])
manifest = json.loads((pack / "manifest.json").read_bytes())
entry, sample = "Pianos/Étude.sfz", "Prises/Prise douce.wav"
assert manifest["format"] == 1 and manifest["name"] == "Piano feutré" and manifest["version"] == "1.0.0"
assert manifest["id"] == "piano-feutre" and [unicodedata.normalize("NFC", name) for name in manifest["instruments"]] == [entry]
assert {unicodedata.normalize("NFC", name) for name in manifest["files"]} == {entry, sample}
assert not (pack / "Content" / "notes.txt").exists()
assert (source / sample).read_bytes() == (pack / "Content" / sample).read_bytes()
mapping = (pack / "Content" / entry).read_text()
assert "#include" not in mapping and "key=60" in mapping
for name, checksum in manifest["files"].items():
    assert hashlib.sha256((pack / "Content" / name).read_bytes()).hexdigest() == checksum
info = ET.parse(expanded / "PackageInfo").getroot()
assert info.get("identifier") == "com.libertymusicsoftware.sfzreborn.library.piano-feutre"
assert info.get("install-location").rstrip("/") == "/Library/Application Support/Liberty Music Software/Liberty SFZ Reborn/Libraries/piano-feutre"
for path in (expanded / "Payload").rglob("*"):
    required = 5 if path.is_dir() else 4
    assert stat.S_IMODE(path.stat().st_mode) & required == required, path.name
print("Graphical publisher recognised an existing key, exported its public key, and delivered a verified signed SFZ library and Mac installer.")
PY

if [[ ${2:-} == --test-installed-reader ]]; then
    bash "$root/packaging/publisher/gui-tests/test-installed-reader.sh" "$work" "$pack"
fi
