"""Build the native Mac author app or bundle the Windows installer tools."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile


def main():
    platform, inspector, output = sys.argv[1:]
    root = Path(__file__).resolve().parents[2]
    base = root / "packaging/publisher"
    if platform not in ("Mac", "Windows"):
        raise ValueError("Unknown publisher kit platform")

    destination = Path(output)
    destination.mkdir(parents=True, exist_ok=True)
    name = destination / f"Liberty-SFZ-Reborn-Publisher-{platform}.zip"
    with tempfile.TemporaryDirectory(dir=destination) as temp:
        if platform == "Mac":
            subprocess.run(["bash", base / "build-studio.sh", Path(inspector).resolve(), Path(temp).resolve()], check=True)
            staged = Path(temp) / "Liberty-Library-Studio-Mac.zip"
        else:
            staged = Path(temp) / name.name
            tools = ["packaging/library_payload.py", "packaging/library_metadata.py",
                     "packaging/library-windows.ps1", "packaging/library-windows.iss"]
            launcher = "Liberty-Publisher-Windows.cmd"
            with zipfile.ZipFile(staged, "w", compression=zipfile.ZIP_DEFLATED) as kit:
                kit.write(base / launcher, launcher)
                kit.write(base / "Guide.txt", "Guide.txt")
                for path in tools:
                    kit.write(root / path, "tools/" + path)
        with zipfile.ZipFile(staged) as kit:
            if kit.testzip() is not None:
                raise OSError("Publisher archive verification failed")
        # Preserve the kit filename consumed by existing download bundles.
        os.replace(staged, name)
    print(name)


if __name__ == "__main__":
    main()
