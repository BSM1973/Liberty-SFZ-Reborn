"""Verify the exact library payload before wrapping it in a system installer."""
import argparse
import hashlib
import json
import pathlib
import sys

sys.dont_write_bytecode = True
from library_metadata import DEMO_DIGEST, validate_metadata


def digest(path, copy=None):
    checksum = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            checksum.update(chunk)
            if copy is not None:
                copy.write(chunk)
    return checksum.hexdigest()


def inspect(root, stage=None):
    root = pathlib.Path(root)
    manifest_path = root / "manifest.json"
    if root.is_symlink() or manifest_path.is_symlink() or manifest_path.stat().st_size > 8 * 1024 * 1024:
        raise ValueError("Invalid manifest or pack directory")
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    pack_id, name, version = (manifest[key] for key in ("id", "name", "version"))
    validate_metadata(pack_id, name, version)
    if type(manifest["format"]) is not int or manifest["format"] != 1 or pack_id != root.name:
        raise ValueError("Unsupported format or mismatched pack directory and id")
    inventory = manifest["files"]
    instruments = manifest["instruments"]
    if (not isinstance(inventory, dict) or not isinstance(instruments, list) or not instruments
            or any(name not in inventory or not name.lower().endswith(".sfz") for name in instruments)):
        raise ValueError("Missing or invalid SFZ inventory")
    expected = {"Content/" + name for name in inventory} | {"manifest.json"}
    if (root / "manifest.sig").exists():
        expected.add("manifest.sig")
    elif pack_id != "glass-studio" or digest(manifest_path) != DEMO_DIGEST:
        raise ValueError("Catalogues for sale must be signed by the publisher")
    if stage is not None:
        stage = pathlib.Path(stage)
        if stage.resolve().is_relative_to(root.resolve()):
            raise ValueError("Installer staging must be outside the source library")
        stage.mkdir()
    found = set()
    for path in root.rglob("*"):
        relative = path.relative_to(root).as_posix()
        if path.is_symlink() or getattr(path, "is_junction", lambda: False)():
            raise ValueError(f"Unexpected symbolic link: {relative}")
        if path.is_dir():
            continue
        if path.is_file() and relative not in expected and (path.name == ".DS_Store" or path.name.startswith("._")):
            continue
        if not path.is_file() or relative not in expected:
            raise ValueError(f"Unexpected package input: {relative}")
        if stage is None:
            checksum = digest(path)
        else:
            installed = stage / relative
            installed.parent.mkdir(parents=True, exist_ok=True)
            with installed.open("xb") as target:
                checksum = digest(path, target)
            installed.chmod(0o644)
        if relative.startswith("Content/") and checksum != inventory[relative[len("Content/"):]]:
            raise ValueError(f"Content does not match manifest: {relative}")
        found.add(relative)
    if found != expected:
        raise ValueError(f"Pack is incomplete: {sorted(expected - found)!r}")
    if stage is not None:
        # The author may create every input with umask 077. Keep private input
        # permissions intact and give all local DAW users access to the payload.
        for directory in (p for p in stage.rglob("*") if p.is_dir()):
            directory.chmod(0o755)
        stage.chmod(0o755)
    return {"id": pack_id, "name": name, "version": version}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pack")
    parser.add_argument("--stage", help="Create a clean installer payload in this new directory")
    args = parser.parse_args()
    try:
        # ASCII JSON transports display names through Windows PowerShell code pages.
        print(json.dumps(inspect(args.pack, args.stage), ensure_ascii=True))
    except (OSError, ValueError, TypeError, KeyError) as error:
        sys.exit(f"Invalid expansion package: {error}")
