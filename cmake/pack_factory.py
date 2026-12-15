"""Pack only the authored SFZ mappings and the exact samples their regions use."""
import ntpath
import os
import pathlib
import subprocess
import sys
import tempfile
import unicodedata
import zipfile

Path = pathlib.Path
AUDIO_EXTENSIONS = {".wav", ".wave", ".aif", ".aiff", ".aifc", ".flac", ".ogg", ".mp3"}


def windows_reserved(name):
    if hasattr(ntpath, "isreserved"):
        return ntpath.isreserved(name)
    return pathlib.PureWindowsPath(name).is_reserved()


def asset(root, parent, ref):
    ref = ref.replace("\\", "/")
    if not ref or ref.startswith("/") or pathlib.PureWindowsPath(ref).drive:
        raise ValueError(f"Factory asset must be relative: {ref}")
    path = parent
    for part in ref.split("/"):
        if part in ("", "."):
            continue
        if part == "..":
            path = path.parent
            path.relative_to(root)
            continue
        if (part.endswith((".", " ")) or any(ord(char) < 32 or char in '<>:"|?*' for char in part)
                or windows_reserved(part)):
            raise ValueError(f"Filename cannot be installed on Mac and Windows: {ref}")
        path = path / part
        if path.is_symlink():
            raise ValueError(f"Symbolic link in factory asset: {path}")
    if not path.is_file() or path.resolve() != path:
        raise ValueError(f"Missing or redirected factory asset: {path}")
    return path


def dep_path(path):
    return path.as_posix().replace("$", "$$").replace("#", "\\#").replace(" ", "\\ ")


def collect_members(helper, root, banks, temp):
    """Inspect each selected SFZ. Flattened mappings are valid while temp exists."""
    if root.is_symlink():
        raise ValueError("Factory root cannot be a symbolic link")
    root = root.resolve(strict=True)
    dependencies = set()
    members = {}
    portable_names = {}

    def add_member(name, source):
        # Catch case and Unicode collisions even when authoring on Linux.
        for item in (name, *name.parents):
            key = unicodedata.normalize("NFC", item.as_posix()).casefold()
            if portable_names.setdefault(key, item.as_posix()) != item.as_posix():
                raise ValueError(f"Factory path collides on case-insensitive disks: {item}")
        members.setdefault(name.as_posix(), source)

    if not banks or len(set(banks)) != len(banks):
        raise ValueError("Factory entries must be nonempty and unique")
    for index, name in enumerate(banks):
        mapping = asset(root, root, name)
        relative = mapping.relative_to(root)
        if relative.as_posix() != name or relative.suffix.lower() != ".sfz":
            raise ValueError(f"Use a normalized SFZ path for the factory entry: {name}")
        flattened = temp / f"{index}.sfz"
        inventory = temp / f"{index}.txt"
        subprocess.run([helper, root, relative, flattened, inventory], check=True)
        add_member(relative, flattened)
        for record in inventory.read_text(encoding="utf-8").splitlines():
            kind, ref = record.split(" ", 1)
            if kind == "mapping":
                dependencies.add(Path(ref))
            elif kind == "sample":
                sample = asset(root, mapping.parent, ref)
                if sample.suffix.lower() not in AUDIO_EXTENSIONS:
                    raise ValueError(f"Unsupported factory audio file: {ref}")
                dependencies.add(sample)
                add_member(sample.relative_to(root), sample)
            else:
                raise ValueError("Unrecognised factory dependency")
    return members, dependencies


def pack(helper, root, entries, output):
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        temp = Path(tmp)
        banks = entries.read_text(encoding="utf-8").splitlines()
        members, dependencies = collect_members(helper, root, banks, temp)
        staged = temp / "factory.zip"
        with zipfile.ZipFile(staged, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=1,
                             allowZip64=False) as archive:
            for name, file in sorted(members.items()):
                archive.write(file, name)
        if staged.stat().st_size >= (2**31 - 1):
            raise ValueError("Embedded factory archive exceeds JUCE's 2 GiB resource limit")
        depfile = output.with_suffix(".d")
        depfile.write_text(dep_path(output) + ": " + " ".join(dep_path(p) for p in sorted(dependencies))
                           + "\n", encoding="utf-8")
        os.replace(staged, output)
        print(f"Embedded {len(banks)} factory banks, {len(members)} files")


if __name__ == "__main__":
    try:
        pack(*(Path(arg) for arg in sys.argv[1:]))
    except (OSError, ValueError, subprocess.CalledProcessError, zipfile.LargeZipFile) as exc:
        sys.exit(f"Factory content: {exc}")
