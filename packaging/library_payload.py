"""Verify the exact library payload before wrapping it in a system installer."""
import hashlib
import json
import pathlib
import sys

sys.dont_write_bytecode = True
from library_metadata import DEMO_DIGEST, validate_metadata


def digest(path):
    checksum = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            checksum.update(chunk)
    return checksum.hexdigest()


def inspect(root):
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
    found = set()
    for path in root.rglob("*"):
        relative = path.relative_to(root).as_posix()
        if path.is_symlink():
            raise ValueError(f"Unexpected symbolic link: {relative}")
        if path.is_dir():
            continue
        if not path.is_file() or relative not in expected:
            raise ValueError(f"Unexpected package input: {relative}")
        if relative.startswith("Content/") and digest(path) != inventory[relative[len("Content/"):]]:
            raise ValueError(f"Content does not match manifest: {relative}")
        found.add(relative)
    if found != expected:
        raise ValueError(f"Pack is incomplete: {sorted(expected - found)!r}")
    return {"id": pack_id, "name": name, "version": version}


if __name__ == "__main__":
    try:
        # ASCII JSON transports display names through Windows PowerShell code pages.
        print(json.dumps(inspect(sys.argv[1]), ensure_ascii=True))
    except (OSError, ValueError, TypeError, KeyError) as error:
        sys.exit(f"Invalid expansion package: {error}")
