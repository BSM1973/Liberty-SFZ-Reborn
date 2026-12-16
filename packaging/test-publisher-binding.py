"""Confirm each shipped player contains the very same RSA public key as the publisher."""
import mmap
from pathlib import Path
import subprocess
import sys


def main():
    key, artefacts = map(Path, sys.argv[1:])
    # The PKCS#1 public key is also contained intact in the Windows SPKI encoding.
    public_der = subprocess.check_output(
        ["openssl", "rsa", "-pubin", "-in", str(key), "-RSAPublicKey_out", "-outform", "DER"]
    )
    if sys.platform == "darwin":
        patterns = ["AU/*.component/Contents/MacOS/*", "VST3/*.vst3/Contents/MacOS/*",
                    "Standalone/*.app/Contents/MacOS/*"]
    else:
        patterns = ["VST3/*.vst3/Contents/x86_64-win/*.vst3", "Standalone/*.exe"]
    for pattern in patterns:
        binaries = list(artefacts.glob(pattern))
        if len(binaries) != 1:
            raise SystemExit(f"Expected one player for {pattern}, found {len(binaries)}")
        binary = binaries[0]
        with binary.open("rb") as source, mmap.mmap(source.fileno(), 0, access=mmap.ACCESS_READ) as data:
            if data.find(public_der) < 0:
                raise SystemExit(f"Publisher identity missing from {binary}")
        print(f"Verified the publisher identity in {binary.relative_to(artefacts)}")


if __name__ == "__main__":
    main()
