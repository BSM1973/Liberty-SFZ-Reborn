"""Interactive preparation of a release; the protected signing key stays on the Mac."""
from pathlib import Path
import re
import subprocess
import sys
import unicodedata


def main():
    source, output, private = map(Path, sys.argv[1:])
    tools = Path(__file__).resolve().parent
    if output.resolve().is_relative_to(source.resolve()):
        raise ValueError("Choisis un dossier de livraison en dehors du dossier source.")
    instruments = sorted(path.relative_to(source).as_posix() for path in source.rglob("*")
                         if path.suffix.lower() == ".sfz" and path.is_file())
    if not instruments:
        raise ValueError("Aucun SFZ dans ce dossier.")
    title = input("Nom de la librairie : ").strip()
    if not title:
        raise ValueError("Le nom est obligatoire.")
    base = unicodedata.normalize("NFKD", title).encode("ascii", "ignore").decode().lower()
    suggested = re.sub(r"[^a-z0-9]+", "-", base).strip("-")
    pack_id = input(f"Identifiant permanent [{suggested}] : ").strip() or suggested
    version = input("Version [1.0.0] : ").strip() or "1.0.0"
    if not re.fullmatch(r"[a-z0-9][a-z0-9-]{0,62}", pack_id) or not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        raise ValueError("Identifiant ou version invalide.")
    for i, name in enumerate(instruments, 1):
        print(f"  {i}. {name}")
    selection = input("Numéros des SFZ jouables, séparés par des virgules (Entrée pour tous) : ").strip()
    indexes = list(dict.fromkeys(int(n.strip()) for n in selection.split(","))) if selection else range(1, len(instruments) + 1)
    if not indexes or any(i < 1 or i > len(instruments) for i in indexes):
        raise ValueError("Sélection invalide.")
    release = output / f"{pack_id}-{version}"
    args = [sys.executable, str(tools / "packaging/build-library.py"), "--inspector",
            str(tools / "RebornInspectFactory"), "--source", str(source), "--id", pack_id,
            "--name", title, "--version", version, "--private-key", str(private), "--output", str(release)]
    for i in indexes:
        args.extend(["--entry", instruments[i - 1]])
    subprocess.run(args, check=True)
    pack = release / pack_id
    subprocess.run(["bash", tools / "packaging/library-macos.sh", pack, release], check=True)
    print(f"Livraison Mac prête dans {release}. Pour Windows, transfère le dossier signé {pack.name} sur le PC.")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
