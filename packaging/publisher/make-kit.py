"""Bundle the publisher's platform tools, preserving the macOS launcher's execute bit."""
import os
from pathlib import Path
import sys
import zipfile


def main():
    platform, inspector, output = sys.argv[1:]
    root = Path(__file__).resolve().parents[2]
    base = root / "packaging/publisher"
    tools = ["packaging/library_payload.py", "packaging/library_metadata.py"]
    if platform == "Mac":
        tools += ["cmake/pack_factory.py", "packaging/build-library.py", "packaging/library-macos.sh"]
        launcher = "Liberty-Publisher.command"
    elif platform == "Windows":
        tools += ["packaging/library-windows.ps1", "packaging/library-windows.iss"]
        launcher = "Liberty-Publisher-Windows.cmd"
    else:
        raise ValueError("Unknown publisher kit platform")

    destination = Path(output)
    destination.mkdir(parents=True, exist_ok=True)
    name = destination / f"Liberty-SFZ-Reborn-Publisher-{platform}.zip"
    staged = name.with_suffix(".tmp")
    with zipfile.ZipFile(staged, "w", compression=zipfile.ZIP_DEFLATED) as kit:
        kit.write(base / launcher, launcher)
        kit.write(base / "Guide.txt", "Guide.txt")
        for path in tools:
            kit.write(root / path, "tools/" + path)
        if platform == "Mac":
            kit.write(inspector, "tools/RebornInspectFactory")
            kit.write(base / "publisher-mac.py", "tools/publisher-mac.py")
    with zipfile.ZipFile(staged) as kit:
        if kit.testzip() is not None:
            raise OSError("Publisher archive verification failed")
        if platform == "Mac":
            for entry in ("tools/RebornInspectFactory", launcher):
                if not (kit.getinfo(entry).external_attr >> 16) & 0o100:
                    raise OSError(f"{entry} must be executable")
    os.replace(staged, name)
    print(name)


if __name__ == "__main__":
    main()
