#!/bin/bash
set -euo pipefail

[[ ${GITHUB_ACTIONS:-} == true && ${RUNNER_ENVIRONMENT:-} == github-hosted && $(uname -s) == Darwin ]]
work=${1:?Supply the temporary Studio test directory}
pack=${2:?Supply the signed pack created by Studio}
root=$(cd "$(dirname "$0")/../../.." && pwd)
libraries="/Library/Application Support/Liberty Music Software/Liberty SFZ Reborn/Libraries"
foreign="$work/fixture-foreign"
[[ ! -e "$libraries/fixture-foreign" && ! -L "$libraries/fixture-foreign" ]]
[[ ! -e "$libraries/piano-feutre" && ! -L "$libraries/piano-feutre" ]]

# Use a private build tree so no distributable reader ever embeds the test key.
cmake -S "$root" -B "$work/player" -DCMAKE_BUILD_TYPE=Release -DREBORN_FACTORY_ONLY=ON \
    -DREBORN_PUBLISHER_PUBLIC_KEY="$work/Keys/PublisherPublicKey.pem"
cmake --build "$work/player" --config Release --target FactoryTest RebornDemoLibrary --parallel 3

# Same WAV and SFZ, valid signature from a different author. It must not be selectable.
cp -R "$pack" "$foreign"
python3 - "$foreign/manifest.json" "$work/entry-path" <<'PY'
import json
from pathlib import Path
import sys
manifest, entry = map(Path, sys.argv[1:])
contents = json.loads(manifest.read_text())
entry.write_text(contents["instruments"][0])
contents.update(id="fixture-foreign")
manifest.write_text(json.dumps(contents, ensure_ascii=False))
PY
(umask 077
    /usr/bin/openssl genrsa -out "$work/other-test-key.pem" 2048
)
/usr/bin/openssl dgst -sha256 -sign "$work/other-test-key.pem" -out "$foreign/manifest.sig" "$foreign/manifest.json"
/usr/bin/pkgbuild --root "$foreign" --install-location "$libraries/fixture-foreign" \
    --identifier com.libertymusicsoftware.test.foreign-fixture --version 1.0 "$work/foreign.pkg"
sudo -n /usr/sbin/installer -pkg "$work/foreign.pkg" -target /

bash "$root/packaging/library-macos.sh" "$work/player/packs/glass-studio" "$work/demo-installer" --test-install
player="$work/player/FactoryTest_artefacts/Release/FactoryTest"
"$player" --publisher-installation "$work"
"$player" --reorder-libraries "$work"
# Use genuine installer-owned permissions instead of granting test-only ownership.
[[ "$(stat -f '%u' "$libraries/glass-studio")" == 0 && -w "$libraries" && -w "$libraries/glass-studio" ]]
"$player" --reopen-library-order "$work"
