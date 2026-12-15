"""Build the signed contents for a Liberty SFZ Reborn expansion installer."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "cmake"))
from pack_factory import collect_members
from library_metadata import validate_metadata, DEMO_DIGEST


def sha256_file(path, destination=None):
    """Hash the exact bytes that are copied into Content, in bounded chunks."""
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
            if destination is not None:
                destination.write(chunk)
    return digest.hexdigest()


def same_release(staged, destination):
    if destination.is_symlink() or not destination.is_dir():
        return False
    expected = {p.relative_to(staged) for p in staged.rglob("*")}
    found = {p.relative_to(destination) for p in destination.rglob("*")}
    if expected != found:
        return False
    for relative in expected:
        existing = destination / relative
        original = staged / relative
        if existing.is_symlink() or existing.is_file() != original.is_file():
            return False
        if original.is_file() and sha256_file(existing) != sha256_file(original):
            return False
    return True


def build(args):
    validate_metadata(args.id, args.name, args.version)
    inspector = args.inspector.resolve(strict=True)
    signing_key = args.private_key.resolve(strict=True) if args.private_key else None
    args.output.mkdir(parents=True, exist_ok=True)
    output = args.output.resolve(strict=True)
    destination = output / args.id
    with tempfile.TemporaryDirectory(prefix=".reborn-", dir=output) as temp:
        work = Path(temp)
        members, _ = collect_members(inspector, args.source, args.entry, work)
        staged = work / "pack"
        content = staged / "Content"
        files = {}
        for name, source in sorted(members.items()):
            if len(name.encode("utf-8")) > 16 * 1024:
                raise ValueError("Library path exceeds the reader's limit")
            if signing_key and source.samefile(signing_key):
                raise ValueError("A signing key cannot be included in library content")
            target = content / name
            target.parent.mkdir(parents=True, exist_ok=True)
            with target.open("xb") as target_stream:
                files[name] = sha256_file(source, target_stream)
        manifest = {"format": 1, "id": args.id, "name": args.name, "version": args.version,
                    "instruments": args.entry, "files": files}
        encoded = json.dumps(manifest, sort_keys=True, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
        if len(encoded) > 8 * 1024 * 1024:
            raise ValueError("Manifest exceeds the reader's 8 MiB limit")
        manifest_path = staged / "manifest.json"
        manifest_path.write_bytes(encoded)
        if args.demo:
            if hashlib.sha256(encoded).hexdigest() != DEMO_DIGEST:
                raise ValueError("--demo is reserved for the unmodified Glass Studio 1.0.0 example")
        else:
            signature = staged / "manifest.sig"
            subprocess.run(["openssl", "dgst", "-sha256", "-sign", str(signing_key),
                            "-sigopt", "rsa_padding_mode:pkcs1", "-out", str(signature),
                            str(manifest_path)], check=True)
            if not 256 <= signature.stat().st_size <= 1024:
                raise ValueError("Expected a 2048 to 8192 bit RSA publisher key")
        try:
            if destination.exists() or destination.is_symlink():
                raise FileExistsError()
            os.rename(staged, destination)
        except OSError:
            if not destination.exists() and not destination.is_symlink():
                raise
            if not same_release(staged, destination):
                raise ValueError("A different release already exists at " + str(destination)
                                 + ". Choose a fresh output directory for this release.")
    print(f"{args.name} {args.version}: {len(args.entry)} instruments, {len(files)} files in {destination}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--inspector", required=True, type=Path, help="Built RebornInspectFactory executable")
    parser.add_argument("--source", required=True, type=Path, help="Private SFZ and samples directory")
    parser.add_argument("--id", required=True, help="Permanent catalogue ID, e.g. glass-studio")
    parser.add_argument("--name", required=True, help="Display name")
    parser.add_argument("--version", required=True, help="Library version, e.g. 1.0.0")
    parser.add_argument("--entry", required=True, action="append", help="Relative SFZ path, repeat for each instrument")
    parser.add_argument("--output", required=True, type=Path, help="Directory under which the pack ID will be created")
    signing = parser.add_mutually_exclusive_group(required=True)
    signing.add_argument("--demo", action="store_true", help="Publish the exact bundled Glass Studio example")
    signing.add_argument("--private-key", type=Path, help="Private RSA publisher key in PEM format")
    args = parser.parse_args()
    try:
        build(args)
    except (ValueError, OSError, subprocess.CalledProcessError) as exc:
        parser.exit(1, f"Could not build library: {exc}\n")


if __name__ == "__main__":
    main()
